import json
import random
import re
import sys
from os import path
from PIL import Image

###
### Convert a description of prefabs and a tile map to a c header file
###
#
# Usage:
#     python3 tilemap_to_h.py description.json [output.h]
#
# Without the second path, the header is written next to the description, with
# the name of the description ("town.json" gives "town.h").
#
# The header declares, for a description with the name "town":
#     town_prefabs    craft::PrefabMapData   the prefabs, tile stacks and effects
#     town_map        craft::TileMapData     the layers of the map
# Give both, and the craft::PixmapData of the tilesheet, to craft::TileMap.
# The tilesheet itself is converted by ../images/pixmap_to_h.py.
#
# The description is a JSON file. README.md in this folder describes it.

EMPTY = 0xFFFF
FLIP_X = 0x01
FLIP_Y = 0x02
ROTATE = {0: 0x00, 90: 0x04, 180: 0x08, 270: 0x0C}
EFFECT_STAMP = 0x01
EFFECT_TINT = 0x02
EFFECT_ALPHA = 0x04
PLACEMENT_FLIP_X = 0x01
LAYER_OPAQUE = 0x01
TILE_OPAQUE = 0x01
TILE_EMPTY = 0x02


def fail(message):
	print('ERROR: ' + message)
	sys.exit(1)


# A color written as "#rrggbb" or "rrggbb"
def parse_color(text, where):
	if not isinstance(text, str) or not re.fullmatch(r'#?[0-9a-fA-F]{6}', text):
		fail('%s: a color is written as "#rrggbb"' % where)
	return int(text.lstrip('#'), 16)


# A value from 0.0 to 1.0, as 0 to 255
def parse_amount(value, name, where):
	if isinstance(value, bool) or not isinstance(value, (int, float)) or not (0 <= value <= 1):
		fail('%s: "%s" must be from 0.0 to 1.0' % (where, name))
	return int(value * 255 + 0.5)


def slugify(text):
	return re.sub(r'[\W_]+', '_', text.lower())


class Converter:
	def __init__(self, description, folder):
		self.d = description
		self.name = slugify(description.get('name', 'map'))

		# The tilesheet: only the number of tiles and what is transparent is needed
		sheet = description['tilesheet']
		self.tw, self.th = sheet['tileSize']
		im = Image.open(path.join(folder, sheet['image'])).convert('RGBA')
		if im.width % self.tw or im.height % self.th:
			fail('The size of the tilesheet image is not a multiple of the tile size')
		self.columns = im.width // self.tw
		self.tile_count = self.columns * (im.height // self.th)
		self.tile_flags = []
		for t in range(self.tile_count):
			x = (t % self.columns) * self.tw
			y = (t // self.columns) * self.th
			alphas = im.crop((x, y, x + self.tw, y + self.th)).getchannel('A').getextrema()
			flags = 0
			if alphas[0] == 255: flags |= TILE_OPAQUE
			if alphas[1] == 0: flags |= TILE_EMPTY
			self.tile_flags.append(flags)

		self.tile_names = description.get('tiles', {})
		for name, index in self.tile_names.items():
			if not isinstance(index, int) or index < 0 or index >= self.tile_count:
				fail('Tile "%s": %s is not the index of a tile of the tilesheet (0 to %d)' % (name, index, self.tile_count - 1))

		# In this script an item is (tile, transforms, effect number, x offset, y offset),
		# and a stack is a tuple of items: what is drawn in one cell, from the bottom
		self.effects = []      # (flags, alpha, amount, color). An effect number is an index + 1
		self.items = []        # stored items: (tile, x, y, transforms, effect number)
		self.stacks = []       # (first item, count)
		self.stack_index = {}  # stack -> index in self.stacks
		self.prefabs = []      # stored prefabs: (name, first item, count, x, y, width, height)
		self.prefab_info = {}  # name -> { cells, depth, offsets, index }
		self.cell_prefabs = {} # stack -> index of the prefab that draws only this stack

		for name, value in description.get('prefabs', {}).items():
			self.add_prefab(name, value)

	# The effect options of an item or of a "place" step, as an effect number (0 = none)
	def effect(self, ref, where):
		flags = alpha = amount = color = 0
		if 'stamp' in ref and 'tint' in ref:
			fail('%s: "stamp" and "tint" cannot be used together, because both set the color' % where)
		if 'stamp' in ref:
			flags |= EFFECT_STAMP
			color = parse_color(ref['stamp'], where)
		if 'tint' in ref:
			tint = ref['tint']
			if not isinstance(tint, dict) or 'color' not in tint:
				fail('%s: "tint" is written as { "color": "#rrggbb", "amount": 0.5 }' % where)
			amount = parse_amount(tint.get('amount', 0.5), 'amount', where)
			if amount:
				flags |= EFFECT_TINT
				color = parse_color(tint['color'], where)
		if 'alpha' in ref:
			alpha = parse_amount(ref['alpha'], 'alpha', where)
			if alpha != 255:
				flags |= EFFECT_ALPHA
		if not flags:
			return 0
		key = (flags, alpha if flags & EFFECT_ALPHA else 0, amount if flags & EFFECT_TINT else 0, color)
		if key not in self.effects:
			if len(self.effects) == 255:
				fail('%s: there are more than 255 different effects' % where)
			self.effects.append(key)
		return self.effects.index(key) + 1

	# One item: a tile index, a tile name, or an object with a tile and options
	def item(self, ref, where):
		transforms = effect = dx = dy = 0
		if isinstance(ref, dict):
			known = ('tile', 'flipX', 'flipY', 'rotate', 'offset', 'stamp', 'tint', 'alpha')
			for key in ref:
				if key not in known:
					fail('%s: an item has no option "%s"' % (where, key))
			rotate = ref.get('rotate', 0)
			if rotate not in ROTATE:
				fail('%s: "rotate" must be 0, 90, 180 or 270' % where)
			if rotate in (90, 270) and self.tw != self.th:
				fail('%s: a tile that is not square cannot be rotated by %d degrees' % (where, rotate))
			transforms |= ROTATE[rotate]
			if ref.get('flipX'): transforms |= FLIP_X
			if ref.get('flipY'): transforms |= FLIP_Y
			dx, dy = ref.get('offset', [0, 0])
			if not (isinstance(dx, int) and isinstance(dy, int)):
				fail('%s: "offset" is two whole numbers of pixels' % where)
			effect = self.effect(ref, where)
			ref = ref.get('tile')
		if isinstance(ref, str):
			if ref not in self.tile_names:
				fail('%s: there is no tile with the name "%s"' % (where, ref))
			ref = self.tile_names[ref]
		if not isinstance(ref, int) or ref < 0 or ref >= self.tile_count:
			fail('%s: %s is not a tile of the tilesheet' % (where, ref))
		return (ref, transforms, effect, dx, dy)

	# One cell: null, one item, or a list of items (the first is at the bottom)
	def stack(self, cell, where):
		if cell is None:
			return None
		if not isinstance(cell, list):
			cell = [cell]
		return self.simplify([self.item(ref, where) for ref in cell])

	def has_offset(self, stack):
		return any(item[3] or item[4] for item in stack or ())

	# An item covers its cell if its tile is opaque, it is not moved and its alpha is not reduced
	def is_opaque(self, item):
		return bool((self.tile_flags[item[0]] & TILE_OPAQUE)
			and not item[3] and not item[4]
			and not (item[2] and (self.effects[item[2] - 1][0] & EFFECT_ALPHA)))

	def is_invisible(self, item):
		if self.tile_flags[item[0]] & TILE_EMPTY:
			return True
		if item[2]:
			flags, alpha, amount, color = self.effects[item[2] - 1]
			return bool((flags & EFFECT_ALPHA) and alpha == 0)
		return False

	# Remove the items that cannot be seen
	def simplify(self, stack):
		out = []
		for item in stack:
			if self.is_invisible(item):
				continue
			if self.is_opaque(item):
				out = []
			out.append(item)
		return tuple(out)

	# A prefab is a list of rows of cells, or an object with "cells" and options
	def add_prefab(self, name, value):
		where = 'Prefab "%s"' % name
		if name in self.tile_names:
			fail('%s has the same name as a tile' % where)
		options = value if isinstance(value, dict) else {'cells': value}
		for key in options:
			if key not in ('cells', 'depth'):
				fail('%s has no option "%s"' % (where, key))
		rows = options.get('cells')
		if not rows or not all(isinstance(row, list) and len(row) == len(rows[0]) for row in rows):
			fail('%s must be a list of rows, each with the same number of cells' % where)
		# The depth line, in pixels from the top of the cells. The default is the bottom edge
		depth = options.get('depth', len(rows) * self.th)
		if not isinstance(depth, int):
			fail('%s: "depth" is a whole number of pixels from the top of the prefab' % where)
		cells = [[self.stack(cell, where) for cell in row] for row in rows]
		self.prefab_info[name] = {
			'cells': cells,
			'depth': depth,
			'offsets': any(self.has_offset(stack) for row in cells for stack in row),
			'index': self.store_prefab(name, cells, depth, where),
		}

	# Store a prefab as items with a position from its origin, which is at the left
	# edge of its cells and on its depth line
	def store_prefab(self, name, cells, depth, where):
		first = len(self.items)
		for cy, row in enumerate(cells):
			for cx, stack in enumerate(row):
				for tile, transforms, effect, dx, dy in stack or ():
					self.items.append((tile, cx * self.tw + dx, cy * self.th + dy - depth, transforms, effect))
		own = self.items[first:]
		if own:
			x0 = min(item[1] for item in own)
			y0 = min(item[2] for item in own)
			x1 = max(item[1] for item in own) + self.tw
			y1 = max(item[2] for item in own) + self.th
		else:
			x0 = y0 = x1 = y1 = 0
		for value in (x0, y0, x1, y1):
			if not -32768 <= value <= 32767:
				fail('%s: an item is more than 32767 pixels from the origin' % where)
		self.prefabs.append((name, first, len(own), x0, y0, x1 - x0, y1 - y0))
		return len(self.prefabs) - 1

	# The prefab that draws one stack, for a single tile that is placed as an object
	def cell_prefab(self, stack, where):
		if stack not in self.cell_prefabs:
			self.cell_prefabs[stack] = self.store_prefab('', [[stack]], self.th, where)
		return self.cell_prefabs[stack]

	# The value of a grid cell for a stack of items
	def cell_value(self, stack):
		if not stack:
			return EMPTY
		if len(stack) == 1 and stack[0][1] == 0 and stack[0][2] == 0:
			return stack[0][0]
		if stack not in self.stack_index:
			self.stack_index[stack] = len(self.stacks)
			self.stacks.append((len(self.items), len(stack)))
			self.items.extend((tile, 0, 0, transforms, effect) for tile, transforms, effect, dx, dy in stack)
		return self.tile_count + self.stack_index[stack]

	# What a grid step draws: the cells of a prefab, or one cell
	def grid_cells(self, ref, where):
		if isinstance(ref, str) and ref in self.prefab_info:
			info = self.prefab_info[ref]
			if info['offsets']:
				fail('%s: prefab "%s" has items with an offset, so it can only be used in a "place" step' % (where, ref))
			return info['cells']
		stack = self.stack(ref, where)
		if self.has_offset(stack):
			fail('%s: an item with an offset can only be used in a prefab or in a "place" step' % where)
		return [[stack]]

	# Returns the grid (rows of stacks) and the placements (x, y, prefab, flags, effect) of a layer
	def build_layer(self, layer, width, height, where):
		grid = [[() for x in range(width)] for y in range(height)]
		placements = []
		for key in layer:
			if key not in ('name', 'objects', 'steps'):
				fail('%s has no option "%s"' % (where, key))

		def put(x, y, stack, replace):
			if stack is None or not (0 <= x < width and 0 <= y < height):
				return
			grid[y][x] = stack if replace else self.simplify(grid[y][x] + stack)

		for number, step in enumerate(layer.get('steps', [])):
			at = '%s, step %d' % (where, number + 1)
			replace = bool(step.get('replace', False))
			if 'fill' in step:
				# The same thing in every cell of a rectangle (the whole layer without "rect")
				x0, y0, w, h = step.get('rect', [0, 0, width, height])
				cells = self.grid_cells(step['fill'], at)
				for y in range(y0, y0 + h):
					for x in range(x0, x0 + w):
						put(x, y, cells[(y - y0) % len(cells)][(x - x0) % len(cells[0])], True)
			elif 'scatter' in step:
				# One of a list of things in some cells, chosen at random from a seed
				rng = random.Random(step.get('seed', 1))
				choices = [self.grid_cells(ref, at)[0][0] for ref in step['scatter']]
				chance = step.get('chance', 0.1)
				x0, y0, w, h = step.get('rect', [0, 0, width, height])
				for y in range(y0, y0 + h):
					for x in range(x0, x0 + w):
						if rng.random() < chance:
							put(x, y, rng.choice(choices), replace)
			elif 'ninepatch' in step:
				# A rectangle of any size from nine tiles: corners, edges and centre
				refs = step['ninepatch']
				if len(refs) != 9:
					fail('%s: "ninepatch" needs 9 tiles' % at)
				patches = [self.grid_cells(ref, at)[0][0] for ref in refs]
				x0, y0, w, h = step['rect']
				for y in range(h):
					for x in range(w):
						px = 0 if x == 0 else (2 if x == w - 1 else 1)
						py = 0 if y == 0 else (2 if y == h - 1 else 1)
						put(x0 + x, y0 + y, patches[py * 3 + px], replace)
			elif 'place' in step:
				# A prefab or a tile at each of a list of positions. It is stored in the
				# cells of the grid if that draws the same picture, and as a placement
				# otherwise
				ref = step['place']
				flags = PLACEMENT_FLIP_X if step.get('flipX') else 0
				effect = self.effect(step, at)
				if isinstance(ref, str) and ref in self.prefab_info:
					info = self.prefab_info[ref]
					cells, depth, prefab, offsets = info['cells'], info['depth'], info['index'], info['offsets']
				else:
					stack = self.stack(ref, at)
					cells, depth, prefab, offsets = [[stack]], self.th, None, self.has_offset(stack)
				as_object = bool(layer.get('objects') or step.get('object') or flags or effect or offsets)
				for position in step['at']:
					if len(position) not in (2, 4) or not all(isinstance(v, int) for v in position):
						fail('%s: a position is [column, row] or [column, row, x offset, y offset]' % at)
					cx, cy, dx, dy = (list(position) + [0, 0])[:4]
					if not (as_object or dx or dy):
						for y, row in enumerate(cells):
							for x, stack in enumerate(row):
								put(cx + x, cy + y, stack, replace)
						continue
					if prefab is None:
						if not cells[0][0]:
							continue
						prefab = self.cell_prefab(cells[0][0], at)
					# The position of a placement is the origin of the prefab: its left
					# edge and its depth line
					px = cx * self.tw + dx
					py = cy * self.th + dy + depth
					if not (-32768 <= px <= 32767 and -32768 <= py <= 32767):
						fail('%s: a placement is more than 32767 pixels from the corner of the map' % at)
					placements.append((px, py, prefab, flags, effect))
			else:
				fail('%s needs one of "fill", "scatter", "ninepatch" or "place"' % at)
		# Placements are drawn in the order of their depth line. Python's sort keeps the
		# order of the description for placements with the same depth line
		placements.sort(key=lambda p: p[1])
		return grid, placements

	def convert(self):
		m = self.d['map']
		width, height = m['size']
		if not 1 <= len(m['layers']) <= 255:
			fail('The map needs 1 to 255 layers')
		layers = []
		for n, layer in enumerate(m['layers']):
			grid, placements = self.build_layer(layer, width, height, 'Layer "%s"' % layer.get('name', n))
			if len(placements) > 65535:
				fail('Layer %d has more than 65535 placements' % n)
			has_grid = any(stack for row in grid for stack in row)
			opaque = all(stack and self.is_opaque(stack[0]) for row in grid for stack in row)
			cells = [self.cell_value(stack) for row in grid for stack in row] if has_grid else None
			layers.append((layer.get('name'), cells, placements, opaque))
		if len(self.stacks) + self.tile_count >= EMPTY:
			fail('There are too many different cells for 16-bit values')
		if len(self.items) > 65535:
			fail('There are more than 65535 items')

		name = self.name
		upper = name.upper()
		out = '#pragma once\n\n'
		out += '#include "data/TileMap.h"\n\n'
		out += '// Made by extras/scripts/maps/tilemap_to_h.py. Change the description and run the script again\n\n'
		out += '// Size of the map\n'
		out += '#define %s_MAP_WIDTH %d\n' % (upper, width)
		out += '#define %s_MAP_HEIGHT %d\n' % (upper, height)
		out += '#define %s_TILE_WIDTH %d\n' % (upper, self.tw)
		out += '#define %s_TILE_HEIGHT %d\n\n' % (upper, self.th)
		if any(layer[0] for layer in layers):
			out += '// Index of each layer\n'
			for index, layer in enumerate(layers):
				if layer[0]:
					out += '#define %s_LAYER_%s %d\n' % (upper, slugify(layer[0]).upper(), index)
			out += '\n'
		if self.prefab_info:
			out += '// Index of each prefab, for TileMap::addPlacement\n'
			for prefab_name, info in self.prefab_info.items():
				out += '#define %s_PREFAB_%s %d\n' % (upper, slugify(prefab_name).upper(), info['index'])
			out += '\n'

		out += '// %d effects: flags (1 = stamp, 2 = tint, 4 = alpha), alpha, tint amount, reserved, color\n' % len(self.effects)
		out += 'static const craft::TileEffectData %s_effects[] = {\n' % name
		for flags, alpha, amount, color in self.effects or [(0, 0, 0, 0)]:
			out += '\t{ %d, %d, %d, 0, 0x%06x },\n' % (flags, alpha, amount, color)
		out += '};\n\n'

		out += '// %d items: tile of the tilesheet, x, y, transforms, effect\n' % len(self.items)
		out += 'static const craft::TileItemData %s_items[] = {\n' % name
		for tile, x, y, transforms, effect in self.items or [(0, 0, 0, 0, 0)]:
			out += '\t{ %d, %d, %d, 0x%02x, %d },\n' % (tile, x, y, transforms, effect)
		out += '};\n\n'

		out += '// %d tile stacks: first item, number of items, reserved\n' % len(self.stacks)
		out += 'static const craft::TileStackData %s_stacks[] = {\n' % name
		for first, count in self.stacks or [(0, 0)]:
			out += '\t{ %d, %d, 0 },\n' % (first, count)
		out += '};\n\n'

		out += '// %d prefabs: first item, number of items, then the bounding box from the origin: x, y, width, height\n' % len(self.prefabs)
		out += 'static const craft::PrefabData %s_prefab_list[] = {\n' % name
		for prefab_name, first, count, x, y, w, h in self.prefabs or [('', 0, 0, 0, 0, 0, 0)]:
			out += '\t{ %d, %d, %d, %d, %d, %d },%s\n' % (first, count, x, y, w, h, (' // ' + prefab_name) if prefab_name else '')
		out += '};\n\n'

		max_above = max([0] + [-p[4] for p in self.prefabs])
		max_below = max([0] + [p[4] + p[6] for p in self.prefabs])
		out += 'static const craft::PrefabMapData %s_prefabs = {\n' % name
		out += '\t.header = 0xB5706602,\n'
		out += '\t.prefabCount = %d,\n' % len(self.prefabs)
		out += '\t.stackCount = %d,\n' % len(self.stacks)
		out += '\t.itemCount = %d,\n' % len(self.items)
		out += '\t.effectCount = %d,\n' % len(self.effects)
		out += '\t.maxAbove = %d,\n' % max_above
		out += '\t.maxBelow = %d,\n' % max_below
		out += '\t.prefabs = %s_prefab_list,\n' % name
		out += '\t.stacks = %s_stacks,\n' % name
		out += '\t.items = %s_items,\n' % name
		out += '\t.effects = %s_effects,\n' % name
		out += '};\n\n'

		size = len(self.effects) * 8 + len(self.items) * 8 + len(self.stacks) * 4 + len(self.prefabs) * 12
		for index, (layer_name, cells, placements, opaque) in enumerate(layers):
			title = 'Layer %d%s' % (index, (' (%s)' % layer_name) if layer_name else '')
			if cells:
				out += '// %s: %dx%d cells. A value under %d is a tile of the tilesheet, 0xffff is an\n' % (title, width, height, self.tile_count)
				out += '// empty cell, and any other value is a tile stack (value - %d)\n' % self.tile_count
				out += 'static const uint16_t %s_layer%d_cells[] = {\n' % (name, index)
				for row in range(height):
					out += '\t' + ''.join('%d,' % v if v != EMPTY else '0xffff,' for v in cells[row * width:(row + 1) * width]) + '\n'
				out += '};\n\n'
				size += len(cells) * 2
			if placements:
				out += '// %s: %d placements, sorted by y: x, y, prefab, flags, effect\n' % (title, len(placements))
				out += 'static const craft::PlacementData %s_layer%d_placements[] = {\n' % (name, index)
				for x, y, prefab, flags, effect in placements:
					out += '\t{ %d, %d, %d, %d, %d },\n' % (x, y, prefab, flags, effect)
				out += '};\n\n'
				size += len(placements) * 8

		out += '// The layers: cells, placements, number of placements, flags (1 = no transparent pixels), reserved\n'
		out += 'static const craft::TileMapLayerData %s_layers[] = {\n' % name
		for index, (layer_name, cells, placements, opaque) in enumerate(layers):
			out += '\t{ %s, %s, %d, %d, 0 },\n' % (
				('%s_layer%d_cells' % (name, index)) if cells else 'nullptr',
				('%s_layer%d_placements' % (name, index)) if placements else 'nullptr',
				len(placements), LAYER_OPAQUE if opaque else 0)
			size += 12
		out += '};\n\n'

		out += 'static const craft::TileMapData %s_map = {\n' % name
		out += '\t.header = 0xB5746D02,\n'
		out += '\t.width = %d,\n' % width
		out += '\t.height = %d,\n' % height
		out += '\t.layerCount = %d,\n' % len(layers)
		out += '\t.reserved = 0,\n'
		out += '\t.tilesheetTileCount = %d,\n' % self.tile_count
		out += '\t.layers = %s_layers,\n' % name
		out += '};\n'

		print('  Map of %dx%d cells' % (width, height))
		for index, (layer_name, cells, placements, opaque) in enumerate(layers):
			print('  Layer %d%s: %s, %d placements' % (index, (' (%s)' % layer_name) if layer_name else '',
				('grid without transparent pixels' if opaque else 'grid with transparent pixels') if cells else 'no grid', len(placements)))
		print('  %d prefabs, %d tile stacks, %d items, %d effects' % (len(self.prefabs), len(self.stacks), len(self.items), len(self.effects)))
		print('  About %d bytes of data' % size)
		return out


def convertFile(description_path, output_path=None):
	print('Processing', description_path, '(tile map)')
	with open(description_path) as f:
		description = json.load(f)
	folder = path.dirname(path.abspath(description_path))
	if 'name' not in description:
		description['name'] = path.splitext(path.basename(description_path))[0]
	out = Converter(description, folder).convert()
	if output_path is None:
		output_path = path.splitext(description_path)[0] + '.h'
	with open(output_path, 'w') as f:
		f.write(out)
	print('  Saved as ' + output_path)


if __name__ == '__main__':
	if len(sys.argv) < 2:
		print('Usage: python3 tilemap_to_h.py description.json [output.h]')
		sys.exit(1)
	convertFile(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None)
