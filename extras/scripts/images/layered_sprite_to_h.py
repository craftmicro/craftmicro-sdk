import json
import re
import sys
from os import path
from PIL import Image

###
### Convert a description of a layered sprite to a c header file
###
#
# Usage:
#     python3 layered_sprite_to_h.py description.json [output.h]
#
# Without the second path, the header is written next to the description, with
# the name of the description ("hero.json" gives "hero.h").
#
# The header declares a craft::LayeredSpriteData with the name of the
# description, for craft::LayeredSprite::Create.
#
# A layered sprite is drawn from parts (small images) that are placed over
# each other. This script takes the parts from one image that is divided into
# tiles, which is how many public sprite packs are supplied: one tile for the
# body, one for the clothes, one for the weapon. The Aseprite script
# ../aseprite/layered-sprite.lua exports the same format from a drawing.
#
# The description is a JSON file:
#
# {
#     "name": "hero",
#     "image": "hero_parts.png",       The image with the parts, from the folder of the description
#     "tileSize": [16, 16],            The size of one tile of the image
#     "margin": 0,                     Optional: the pixels between two tiles
#     "size": [16, 18],                The size of the sprite
#     "parts": {                       A name for each tile that is used: [column, row]
#         "body": [0, 0],
#         "sword": [5, 0]
#     },
#     "poses": {                       Optional: named lists of layers, for use in frames
#         "stand": [["body", 0, 2], ["sword", 0, 2]]
#     },
#     "animations": {
#         "Stand": { "frames": [ { "duration": 1.0, "pose": "stand" } ] },
#         "Walk": { "direction": "forward", "frames": [
#             { "duration": 0.15, "pose": "stand" },
#             { "duration": 0.15, "layers": [["body", 0, 1], ["sword", 0, 0]], "flipX": false }
#         ] }
#     }
# }
#
# A layer is [part, x, y] or [part, x, y, "flipX"]: the position of the top-left
# corner of the tile of the part in the sprite. Layers are drawn in order, so
# the first is at the bottom. A frame has "layers" or the name of a "pose", and
# optionally "offset": [x, y], which moves all its layers, and "flipX": true,
# which mirrors the whole frame inside the width of the sprite. "direction" is
# "forward" (the default), "reverse", "pingpong" (first frame to last frame and
# back) or "pingpong-reverse" (last frame to first frame and back). "repeats" is
# the number of passes through the frames in one direction, from 1 to 255, after
# which the animation stops. 0 (the default) loops forever.
#
# The transparent border of each tile is not stored. Colors are stored in a
# palette of at most 256 colors. A pixel with an alpha under 128 is transparent
# and every other pixel is opaque, because LayeredSprite draws no partial alpha.

FLIP_H = 1
DIRECTIONS = {'forward': 'Forward', 'reverse': 'Reverse', 'pingpong': 'PingPong', 'pingpong-reverse': 'PingPongReverse'}


def fail(message):
	print('ERROR: ' + message)
	sys.exit(1)


def slugify(text):
	return re.sub(r'[\W_]+', '_', text.lower())


def convert(d, folder):
	name = slugify(d.get('name', 'sprite'))
	im = Image.open(path.join(folder, d['image'])).convert('RGBA')
	tw, th = d['tileSize']
	margin = d.get('margin', 0)
	width, height = d['size']

	# The palette. Entry 0 is transparent
	palette = [0x00000000]
	parts = {}      # name -> index
	part_list = []  # (name, width, height, left, top, pixels): left and top are the border that was removed
	for part_name, (column, row) in d['parts'].items():
		x = column * (tw + margin)
		y = row * (th + margin)
		if x + tw > im.width or y + th > im.height:
			fail('Part "%s": tile %d,%d is outside the image' % (part_name, column, row))
		tile = im.crop((x, y, x + tw, y + th))
		# Only pixels with an alpha of 128 or more are drawn
		solid = tile.getchannel('A').point(lambda a: 255 if a >= 128 else 0)
		box = solid.getbbox()
		if not box:
			fail('Part "%s": the tile has no pixels' % part_name)
		pixels = []
		for py in range(box[1], box[3]):
			for px in range(box[0], box[2]):
				r, g, b, a = tile.getpixel((px, py))
				color = 0 if a < 128 else (0xff000000 | (r << 16) | (g << 8) | b)
				if color not in palette:
					if len(palette) == 256:
						fail('The parts have more than 255 colors')
					palette.append(color)
				pixels.append(palette.index(color))
		parts[part_name] = len(part_list)
		part_list.append((part_name, box[2] - box[0], box[3] - box[1], box[0], box[1], pixels))
	if len(part_list) > 255:
		fail('There are more than 255 parts')

	poses = d.get('poses', {})

	# A layer of a frame: (part index, orientation, x, y, start, stride x, stride y)
	def layer(ref, offset, flip_frame, where):
		if len(ref) not in (3, 4) or ref[0] not in parts or (len(ref) == 4 and ref[3] != 'flipX'):
			fail('%s: a layer is [part, x, y] or [part, x, y, "flipX"], and %s is not' % (where, json.dumps(ref)))
		index = parts[ref[0]]
		part_name, w, h, left, top, pixels = part_list[index]
		flip = (len(ref) == 4)
		# Position of the stored pixels: the tile is flipped inside its own width first
		x = ref[1] + ((tw - left - w) if flip else left) + offset[0]
		y = ref[2] + top + offset[1]
		if flip_frame:
			x = width - x - w
			flip = not flip
		if flip:
			return (index, FLIP_H, x, y, w - 1, -1, w)
		return (index, 0, x, y, 0, 1, w)

	anims = []
	for anim_name, anim in d['animations'].items():
		direction = anim.get('direction', 'forward')
		if direction not in DIRECTIONS:
			fail('Animation "%s": "direction" must be forward, reverse, pingpong or pingpong-reverse' % anim_name)
		repeats = int(anim.get('repeats', 0))
		if not 0 <= repeats <= 255:
			fail('Animation "%s": "repeats" must be from 0 to 255' % anim_name)
		frames = []
		for number, frame in enumerate(anim['frames']):
			where = 'Animation "%s", frame %d' % (anim_name, number + 1)
			if 'pose' in frame:
				if frame['pose'] not in poses:
					fail('%s: there is no pose "%s"' % (where, frame['pose']))
				refs = poses[frame['pose']]
			elif 'layers' in frame:
				refs = frame['layers']
			else:
				fail('%s needs "layers" or "pose"' % where)
			offset = frame.get('offset', [0, 0])
			layers = [layer(ref, offset, bool(frame.get('flipX')), where) for ref in refs]
			if len(layers) > 255:
				fail('%s has more than 255 layers' % where)
			frames.append((float(frame.get('duration', 0.1)), layers))
		if not 1 <= len(frames) <= 255:
			fail('Animation "%s" needs 1 to 255 frames' % anim_name)
		anims.append((anim_name, DIRECTIONS[direction], repeats, frames))
	if not 1 <= len(anims) <= 255:
		fail('The sprite needs 1 to 255 animations')

	out = '#pragma once\n\n'
	out += '#include "display/Sprite.h"\n\n'
	out += '// Made by extras/scripts/images/layered_sprite_to_h.py. Change the description and run the script again\n\n'
	out += '// Index of each animation, for LayeredSprite::animation\n'
	for index, anim in enumerate(anims):
		out += '#define %s_ANIM_%s %d\n' % (name.upper(), slugify(anim[0]).upper(), index)
	out += '\n'

	out += '// Palette (%d entries)\n' % len(palette)
	out += 'static const craft::color8888 %s_palette[] = {\n' % name
	for i in range(0, len(palette), 8):
		out += '\t' + ''.join('0x%08x,' % c for c in palette[i:i + 8]) + '\n'
	out += '};\n\n'

	size = len(palette) * 4
	for index, (part_name, w, h, left, top, pixels) in enumerate(part_list):
		out += '// Part "%s": %dx%d pixels\n' % (part_name, w, h)
		out += 'static const uint8_t %s_part%d_data[] = {\n' % (name, index)
		for row in range(h):
			out += '\t' + ''.join('0x%02x,' % v for v in pixels[row * w:(row + 1) * w]) + '\n'
		out += '};\n\n'
		size += len(pixels)

	out += 'static const craft::SpritePart %s_parts[] = {\n' % name
	for index, (part_name, w, h, left, top, pixels) in enumerate(part_list):
		out += '\t{ .width = %d, .height = %d, .anchorX = 0, .anchorY = 0, .partData = %s_part%d_data },\n' % (w, h, name, index)
	out += '};\n\n'

	for a, (anim_name, direction, repeats, frames) in enumerate(anims):
		for f, (duration, layers) in enumerate(frames):
			out += '// Animation "%s", frame %d: part, orientation, x, y, start, stride x, stride y\n' % (anim_name, f)
			out += 'static const craft::SpriteLayer %s_anim%d_frame%d_layers[] = {\n' % (name, a, f)
			for l in layers:
				out += '\t{ %d, %d, %d, %d, %d, %d, %d },\n' % l
			out += '};\n\n'
		out += 'static const craft::SpriteFrame %s_anim%d_frames[] = {\n' % (name, a)
		for f, (duration, layers) in enumerate(frames):
			out += '\t{ .duration = %.4f, .layerCount = %d, .layerData = %s_anim%d_frame%d_layers },\n' % (duration, len(layers), name, a, f)
		out += '};\n\n'

	out += 'static const craft::SpriteAnim %s_anims[] = {\n' % name
	for a, (anim_name, direction, repeats, frames) in enumerate(anims):
		out += '\t// Animation "%s"\n' % anim_name
		out += '\t{ .direction = craft::AnimationDirection::%s, .repeats = %d, .anchorX = 0, .anchorY = 0, .frameCount = %d, .frameData = %s_anim%d_frames },\n' % (direction, repeats, len(frames), name, a)
	out += '};\n\n'

	out += '// Animation names. For each animation: one byte with the length, then the characters\n'
	out += 'static const int8_t %s_names[] = {\n' % name
	for anim in anims:
		text = anim[0].encode('ascii')
		if len(text) > 127:
			fail('The name of animation "%s" is longer than 127 characters' % anim[0])
		out += '\t' + ''.join('0x%02x,' % v for v in [len(text)] + list(text)) + '\n'
	out += '};\n\n'

	out += 'static const craft::LayeredSpriteData %s = {\n' % name
	# The count is stored minus 1, so that 256 entries fit in 8 bits
	out += '\t.paletteCount = %d, // Number of palette entries minus 1\n' % (len(palette) - 1)
	out += '\t.paletteData = %s_palette,\n' % name
	out += '\t.partCount = %d,\n' % len(part_list)
	out += '\t.partData = %s_parts,\n' % name
	out += '\t.animCount = %d,\n' % len(anims)
	out += '\t.animData = %s_anims,\n' % name
	out += '\t.animNames = %s_names,\n' % name
	out += '\t.width = %d,\n' % width
	out += '\t.height = %d,\n' % height
	out += '\t.anchorX = 0,\n'
	out += '\t.anchorY = 0\n'
	out += '};\n'

	print('  %d parts, %d colors, %d animations, %d bytes of pixels and palette' % (len(part_list), len(palette) - 1, len(anims), size))
	return out


def convertFile(description_path, output_path=None):
	print('Processing', description_path, '(layered sprite)')
	with open(description_path) as f:
		description = json.load(f)
	if 'name' not in description:
		description['name'] = path.splitext(path.basename(description_path))[0]
	out = convert(description, path.dirname(path.abspath(description_path)))
	if output_path is None:
		output_path = path.splitext(description_path)[0] + '.h'
	with open(output_path, 'w') as f:
		f.write(out)
	print('  Saved as ' + output_path)


if __name__ == '__main__':
	if len(sys.argv) < 2:
		print('Usage: python3 layered_sprite_to_h.py description.json [output.h]')
		sys.exit(1)
	convertFile(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None)
