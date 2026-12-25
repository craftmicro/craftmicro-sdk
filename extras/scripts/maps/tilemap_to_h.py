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
#     town_prefabs    craft::PrefabMapData   the prefabs
#     town_map        craft::TileMapData     the grid of the map
# Give both, and the craft::PixmapData of the tilesheet, to craft::TileMap.
# The tilesheet itself is converted by ../images/pixmap_to_h.py.
#
# The description is a JSON file. README.md in this folder describes it.

EMPTY = 0xFFFF
MAX_ITEMS = 8
NO_OFFSET = 0x88
FLIP_X = 0x01
FLIP_Y = 0x02
ROTATE = {0: 0x00, 90: 0x04, 180: 0x08, 270: 0x0C}
STAMP = 0x10
ALPHA = 0x20
TINT = 0x40
WRAP = 0x80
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

		# Each different stack of items is stored once
		self.items = []        # (index, position, transforms, transform data)
		self.tiles = []        # (first item, count, flags)
		self.stack_index = {}  # stack (tuple of items) -> index of the prefab tile
		self.prefabs = []      # (name, width, height, first tile)
		self.prefab_cells = {} # name -> rows of stacks (None for an empty cell)

		for name, rows in description.get('prefabs', {}).items():
			self.add_prefab(name, rows)

	# One item: a tile index, a tile name, or an object with a tile and transforms
	def item(self, ref, where):
		transforms = 0
		position = NO_OFFSET
		data = 0
		if isinstance(ref, dict):
			known = ('tile', 'flipX', 'flipY', 'rotate', 'offset', 'wrap', 'stamp', 'tint', 'alpha')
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
			if not (-8 <= dx <= 7 and -8 <= dy <= 7):
				fail('%s: each "offset" must be from -8 to 7' % where)
			position = ((dx + 8) << 4) | (dy + 8)
			if ref.get('wrap') and position != NO_OFFSET: transforms |= WRAP
			# The three effects share one 32-bit value: a color in the lower 3 bytes
			# (stamp or tint) and an alpha or amount in the upper byte (alpha or tint)
			if 'stamp' in ref and 'tint' in ref:
				fail('%s: an item can have "stamp" or "tint", not both' % where)
			if 'alpha' in ref and 'tint' in ref:
				fail('%s: an item can have "alpha" or "tint", not both' % where)
			if 'stamp' in ref:
				transforms |= STAMP
				data |= parse_color(ref['stamp'], where)
			if 'tint' in ref:
				tint = ref['tint']
				if not isinstance(tint, dict) or 'color' not in tint:
					fail('%s: "tint" is written as { "color": "#rrggbb", "amount": 0.5 }' % where)
				amount = parse_amount(tint.get('amount', 0.5), 'amount', where)
				if amount:
					transforms |= TINT
					data |= (amount << 24) | parse_color(tint['color'], where)
			if 'alpha' in ref:
				alpha = parse_amount(ref['alpha'], 'alpha', where)
				if alpha != 255:
					transforms |= ALPHA
					data |= alpha << 24
			ref = ref.get('tile')
		if isinstance(ref, str):
			if ref not in self.tile_names:
				fail('%s: there is no tile with the name "%s"' % (where, ref))
			ref = self.tile_names[ref]
		if not isinstance(ref, int) or ref < 0 or ref >= self.tile_count:
			fail('%s: %s is not a tile of the tilesheet' % (where, ref))
		return (ref, position, transforms, data)

	# One cell of a prefab: null, one item, or a list of items (the first is at the bottom)
	def stack(self, cell, where):
		if cell is None:
			return None
		if not isinstance(cell, list):
			cell = [cell]
		return self.simplify([self.item(ref, where) for ref in cell])

	# The same rule as TileMap::getItems: an opaque tile covers the cell unless an offset
	# moves a part of it out of the cell without wrapping, or its alpha is reduced
	def is_opaque(self, item):
		return bool((self.tile_flags[item[0]] & TILE_OPAQUE)
			and (item[1] == NO_OFFSET or (item[2] & WRAP))
			and not (item[2] & ALPHA))

	def is_invisible(self, item):
		return bool((self.tile_flags[item[0]] & TILE_EMPTY) or ((item[2] & ALPHA) and (item[3] >> 24) == 0))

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

	def add_prefab(self, name, rows):
		where = 'Prefab "%s"' % name
		if name in self.tile_names:
			fail('%s has the same name as a tile' % where)
		if not rows or not all(isinstance(row, list) and len(row) == len(rows[0]) for row in rows):
			fail('%s must be a list of rows, each with the same number of cells' % where)
		height, width = len(rows), len(rows[0])
		if not (1 <= width <= 16 and 1 <= height <= 16):
			fail('%s must be 1 to 16 cells in each direction' % where)
		cells = [[self.stack(cell, where) for cell in row] for row in rows]
		first = len(self.tiles)
		for row in cells:
			for stack in row:
				# The tiles of a prefab are stored together, so they are not shared here
				self.tiles.append(self.store_tile(stack or ()))
		self.prefabs.append((name, width, height, first))
		self.prefab_cells[name] = cells

	def store_tile(self, stack):
		first = len(self.items)
		self.items.extend(stack)
		flags = TILE_OPAQUE if any(self.is_opaque(item) for item in stack) else 0
		return (first, len(stack), flags)

	# The value of a map cell for a stack of items
	def cell_value(self, stack):
		if not stack:
			return EMPTY
		if len(stack) == 1 and stack[0][1] == NO_OFFSET and stack[0][2] == 0:
			return stack[0][0]
		if stack not in self.stack_index:
			# Use a tile of a prefab that has the same items, or add a tile
			for index, (first, count, flags) in enumerate(self.tiles):
				if tuple(self.items[first:first + count]) == stack:
					self.stack_index[stack] = index
					break
			else:
				self.stack_index[stack] = len(self.tiles)
				self.tiles.append(self.store_tile(stack))
		return self.tile_count + self.stack_index[stack]

	# What a step places: the name of a prefab, or one cell
	def placement(self, ref, where):
		if isinstance(ref, str) and ref in self.prefab_cells:
			return self.prefab_cells[ref]
		return [[self.stack(ref, where)]]

	def build_layer(self, layer, width, height, where):
		grid = [[() for x in range(width)] for y in range(height)]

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
				cells = self.placement(step['fill'], at)
				for y in range(y0, y0 + h):
					for x in range(x0, x0 + w):
						put(x, y, cells[(y - y0) % len(cells)][(x - x0) % len(cells[0])], True)
			elif 'scatter' in step:
				# One of a list of things in some cells, chosen at random from a seed
				rng = random.Random(step.get('seed', 1))
				choices = [self.placement(ref, at)[0][0] for ref in step['scatter']]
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
				patches = [self.placement(ref, at)[0][0] for ref in refs]
				x0, y0, w, h = step['rect']
				for y in range(h):
					for x in range(w):
						px = 0 if x == 0 else (2 if x == w - 1 else 1)
						py = 0 if y == 0 else (2 if y == h - 1 else 1)
						put(x0 + x, y0 + y, patches[py * 3 + px], replace)
			elif 'place' in step:
				# A prefab or a tile at each of a list of positions
				cells = self.placement(step['place'], at)
				for x0, y0 in step['at']:
					for y, row in enumerate(cells):
						for x, stack in enumerate(row):
							put(x0 + x, y0 + y, stack, replace)
			else:
				fail('%s needs one of "fill", "scatter", "ninepatch" or "place"' % at)
		return grid

	def convert(self):
		m = self.d['map']
		width, height = m['size']
		layers = [self.build_layer(layer, width, height, 'Layer "%s"' % layer.get('name', n)) for n, layer in enumerate(m['layers'])]
		if not 1 <= len(layers) <= 255:
			fail('The map needs 1 to 255 layers')

		# What is drawn in each cell, over all layers
		opaque = True
		for y in range(height):
			for x in range(width):
				stack = ()
				for grid in layers:
					stack = self.simplify(stack + grid[y][x])
				if len(stack) > MAX_ITEMS:
					fail('Cell %d,%d has %d items. At most %d are drawn' % (x, y, len(stack), MAX_ITEMS))
				if not stack or not self.is_opaque(stack[0]):
					opaque = False

		cells = [self.cell_value(grid[y][x]) for grid in layers for y in range(height) for x in range(width)]
		if len(self.tiles) + self.tile_count >= EMPTY:
			fail('There are too many different cells for 16-bit values')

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
		if self.prefabs:
			out += '// Index of each prefab in %s_prefabs.prefabs\n' % name
			for index, prefab in enumerate(self.prefabs):
				out += '#define %s_PREFAB_%s %d\n' % (upper, slugify(prefab[0]).upper(), index)
			out += '\n'

		items = self.items or [(0, NO_OFFSET, 0, 0)]
		out += '// %d items: tile of the tilesheet, position offset, transforms, transform data\n' % len(self.items)
		out += 'static const craft::PrefabItemData %s_prefab_items[] = {\n' % name
		for index, position, transforms, data in items:
			out += '\t{ %d, 0x%02x, 0x%02x, %s },\n' % (index, position, transforms, ('0x%08x' % data) if data else '0')
		out += '};\n\n'

		tiles = self.tiles or [(0, 0, 0)]
		out += '// %d prefab tiles: first item, number of items, flags\n' % len(self.tiles)
		out += 'static const craft::PrefabTileData %s_prefab_tiles[] = {\n' % name
		for first, count, flags in tiles:
			out += '\t{ %d, %d, %d },\n' % (first, count, flags)
		out += '};\n\n'

		prefabs = self.prefabs or [('', 1, 1, 0)]
		out += '// %d prefabs: size, reserved, first tile\n' % len(self.prefabs)
		out += 'static const craft::PrefabData %s_prefab_list[] = {\n' % name
		for prefab_name, w, h, first in prefabs:
			out += '\t{ 0x%02x, 0, %d },%s\n' % (((w - 1) << 4) | (h - 1), first, (' // %s, %dx%d' % (prefab_name, w, h)) if prefab_name else '')
		out += '};\n\n'

		out += 'static const craft::PrefabMapData %s_prefabs = {\n' % name
		out += '\t.header = 0xB5706601,\n'
		out += '\t.prefabCount = %d,\n' % len(self.prefabs)
		out += '\t.tileCount = %d,\n' % len(self.tiles)
		out += '\t.itemCount = %d,\n' % len(self.items)
		out += '\t.reserved = 0,\n'
		out += '\t.prefabs = %s_prefab_list,\n' % name
		out += '\t.tiles = %s_prefab_tiles,\n' % name
		out += '\t.items = %s_prefab_items,\n' % name
		out += '};\n\n'

		out += '// %d layers of %dx%d cells. A value under %d is a tile of the tilesheet,\n' % (len(layers), width, height, self.tile_count)
		out += '// 0xffff is an empty cell, and any other value is a prefab tile (value - %d)\n' % self.tile_count
		out += 'static const uint16_t %s_map_cells[] = {\n' % name
		for row in range(len(layers) * height):
			if row % height == 0:
				out += '\t// Layer %d\n' % (row // height)
			out += '\t' + ''.join('%d,' % v if v != EMPTY else '0xffff,' for v in cells[row * width:(row + 1) * width]) + '\n'
		out += '};\n\n'

		out += '// Flags of each tile of the tilesheet: 1 = every pixel is opaque, 2 = every pixel is transparent\n'
		out += 'static const uint8_t %s_map_tile_flags[] = {\n' % name
		for i in range(0, self.tile_count, self.columns):
			out += '\t' + ''.join('%d,' % f for f in self.tile_flags[i:i + self.columns]) + '\n'
		out += '};\n\n'

		out += 'static const craft::TileMapData %s_map = {\n' % name
		out += '\t.header = 0xB5746D01,\n'
		out += '\t.width = %d,\n' % width
		out += '\t.height = %d,\n' % height
		out += '\t.layerCount = %d,\n' % len(layers)
		out += '\t.flags = %d,\n' % (1 if opaque else 0)
		out += '\t.tilesheetTileCount = %d,\n' % self.tile_count
		out += '\t.cells = %s_map_cells,\n' % name
		out += '\t.tileFlags = %s_map_tile_flags,\n' % name
		out += '};\n'

		print('  Map of %dx%d cells in %d layer(s), %s' % (width, height, len(layers), 'opaque' if opaque else 'with transparent pixels'))
		print('  %d prefabs, %d prefab tiles, %d items' % (len(self.prefabs), len(self.tiles), len(self.items)))
		print('  %d bytes of data' % (len(cells) * 2 + len(self.tiles) * 4 + len(self.items) * 8 + len(self.prefabs) * 4 + self.tile_count))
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
