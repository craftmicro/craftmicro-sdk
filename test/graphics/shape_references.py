import math
import sys
from os import path

###
### Make the reference pictures for the tests of the rasteriser and of Shape
###
#
# Usage, from any folder:
#     python3 test/graphics/shape_references.py
#
# Writes ShapeReferences.h next to this script. Run it again after a change to
# the importer (extras/scripts/vector/svg_to_h.py) or to the drawing, and after
# examples/resources/craftmicro_icon_flat.h is made again.
#
# Each picture is the flat icon of the examples, drawn by the importer from
# the same edges that it writes to the header, with a matrix. The tests draw
# the header with the same matrix and compare the pixels. The importer draws
# with floating point and has no code in common with the rasteriser.
#
# A picture is stored as runs of equal pixels: a count, then the pixel as
# ARGB (not multiplied by its alpha).

here = path.dirname(path.abspath(__file__))
sdk = path.normpath(path.join(here, '../..'))
sys.path.insert(0, path.join(sdk, 'extras/scripts/vector'))
import svg_to_h

# The importer's preview has 16 rows per pixel. More rows are closer to the
# exact covered area of each pixel
svg_to_h.SAMPLES = 64

DRAWING = 'examples/resources/craftmicro_icon/craftmicro-icon-flat.svg'
OPTIONS = ['x-background', 'o-centre']   # as for examples/resources/craftmicro_icon_flat.h


# The matrix that craft::Matrix makes from the scale, rotation and position of a
# display object: (a, b, c, d, tx, ty), from the pixels of the shape to the
# pixels of the picture
def object_matrix(scale_x, scale_y, degrees, x, y):
	c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
	return (c * scale_x, s * scale_y, -s * scale_x, c * scale_y, x, y)


# name, width, height of the picture, then the display object: scale x, scale y, rotation in degrees, x, y
REFERENCES = [
	('half', 160, 120, 0.5, 0.5, 0, 80.0, 60.0),
	('turned', 200, 160, 0.6, 0.6, 25, 100.0, 80.0),
	('mirrored', 120, 100, -0.3, 0.3, 0, 60.0, 50.0),
	('stretched', 150, 210, 0.4, 0.8, -70, 75.25, 105.5),
]

conversion = svg_to_h.Conversion(path.join(sdk, DRAWING), svg_to_h.read_options(list(OPTIONS)))
if conversion.problems:
	sys.exit('The drawing did not convert: ' + '; '.join(conversion.problems))
ox, oy = conversion.origin
grid = svg_to_h.GRID

out = '#pragma once\n\n'
out += '#include <stdint.h>\n\n'
out += '// Made by test/graphics/shape_references.py. Do not edit: change the script and run it again\n'
out += '// The drawing is ' + DRAWING + ' with the options ' + ' '.join(OPTIONS) + '\n\n'
out += '// A picture of the flat icon, drawn by the importer with a matrix\n'
out += 'struct ShapeReference {\n'
out += '\tconst char* name;\n'
out += '\tint width;\n'
out += '\tint height;\n'
out += '\tfloat scaleX;         // the display object that gives the matrix\n'
out += '\tfloat scaleY;\n'
out += '\tfloat rotation;       // in degrees\n'
out += '\tfloat x;\n'
out += '\tfloat y;\n'
out += '\tfloat matrix[6];      // a, b, c, d, tx, ty of craft::Matrix\n'
out += '\tconst uint32_t* runs; // pairs: the number of pixels, then the pixel as ARGB\n'
out += '\tuint32_t runCount;\n'
out += '};\n\n'

names = []
def number(v):
	text = '%.9g' % v
	return text + ('f' if '.' in text or 'e' in text else '.0f')


for name, width, height, scale_x, scale_y, degrees, x, y in REFERENCES:
	m = object_matrix(scale_x, scale_y, degrees, x, y)
	# The edges of the conversion are in units of the drawing, before the origin is taken off
	a, b, c, d, tx, ty = m
	units = (a, b, c, d, tx * grid - (a * ox + c * oy), ty * grid - (b * ox + d * oy))
	image, wrong = svg_to_h.render_edges(conversion.pieces, conversion.fills, width, height, units)
	if wrong > 0.02:
		sys.exit('The picture "%s" has a wrong area of %.3f pixels' % (name, wrong))
	runs = []
	for r, g, bl, al in image.get_flattened_data():
		pixel = (al << 24) | (r << 16) | (g << 8) | bl if al else 0
		if runs and runs[-1][1] == pixel:
			runs[-1][0] += 1
		else:
			runs.append([1, pixel])
	out += 'static const uint32_t shape_reference_%s_runs[] = {\n' % name
	for i in range(0, len(runs), 6):
		out += '\t' + ' '.join('%d, 0x%08x,' % (count, pixel) for count, pixel in runs[i:i + 6]) + '\n'
	out += '};\n\n'
	out += 'static const ShapeReference shape_reference_%s = {\n' % name
	out += '\t"%s", %d, %d,\n' % (name, width, height)
	out += '\t' + ', '.join(number(v) for v in (scale_x, scale_y, degrees, x, y)) + ',\n'
	out += '\t{ ' + ', '.join(number(v) for v in m) + ' },\n'
	out += '\tshape_reference_%s_runs, %d\n' % (name, len(runs))
	out += '};\n\n'
	names.append(name)
	print('%s: %d x %d pixels, %d runs' % (name, width, height, len(runs)))

out += 'static const ShapeReference* const shape_references[] = { ' + ', '.join('&shape_reference_' + n for n in names) + ' };\n'
out += 'static const int shape_reference_count = %d;\n' % len(names)
with open(path.join(here, 'ShapeReferences.h'), 'w') as f:
	f.write(out)
print('Saved as', path.join(here, 'ShapeReferences.h'))
