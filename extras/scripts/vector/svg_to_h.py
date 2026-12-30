import math
import re
import sys
import xml.etree.ElementTree as ET
from glob import glob
from os import path
from PIL import Image, ImageChops, ImageColor

###
### Convert an SVG drawing to a c header file with a craft::ShapeData
###
#
# Usage:
#     python3 svg_to_h.py                              every .svg file in the resources folder
#     python3 svg_to_h.py drawing.svg [output.h] [options]
#
# Without the second path, the header is written next to the drawing, with the
# name of the drawing ("my-icon.svg" gives "my_icon.h" and the variable
# "my_icon"). A picture of the result is written next to the header as
# "preview.<name>.png".
#
# Options are part of the file name, as for images ("logo.s-0.5.o-centre.svg"),
# or follow the paths on the command line ("s-0.5 o-centre"):
#
#     s-___   Scale. s-2 makes a shape of twice the size. Default 1
#     o-___   Origin, the point that the shape is placed by and rotates about:
#             o-topleft, o-centre (the centre of the viewBox) or a point in the
#             coordinates of the drawing (o-120,45.5). Without the option, the
#             origin is the centre of the element named "_origin" if the drawing
#             has one (it is not drawn), or else the top left
#     x-___   Elements to leave out, separated by commas. A number is the
#             number of an element in paint order (the script prints the
#             list). x-background leaves out the first element if it is a
#             rectangle of the size of the viewBox. Example: x-background,4
#     t-___   Tolerance in pixels for replacing cubic curves and arcs by
#             quadratic curves. Default 0.05
#     j-___   Tolerance in pixels for joining curves into fewer curves
#             (simplification). Default 0, which joins nothing
#     c-___   Corner angle in degrees. Edges that meet at a larger angle are
#             never joined. Default 15
#     m-___   Minimum length of an edge in pixels. Shorter edges are removed.
#             Default 0.125
#
# What the script does is described in RASTERISER.md ("Importer") at the top
# of the SDK. In short: it reads the filled elements of the drawing, replaces
# every curve by quadratic curves, cuts all outlines where they cross, finds
# the fill on each side of every piece, removes the pieces that are hidden or
# that have one fill on both sides, and joins what can be joined. The result
# is a list of edges that do not cross, each with the fill on its left and on
# its right, which is what craft::Rasteriser reads.
#
# A fill is a color, a linear gradient or a radial gradient (also one whose
# rings are ellipses). Of a gradient the script reads the stops, the position,
# gradientUnits, gradientTransform and a reference to another gradient (href).
#
# A stroke is converted to a filled area: the script makes the outline of the
# stroke (its two sides, its joins and its caps) and treats it as one more
# filled element, drawn over the fill of its own element. It reads
# stroke-width, stroke-linecap, stroke-linejoin, stroke-miterlimit,
# stroke-opacity and paint-order. The shape that is written has no strokes,
# so the width of a stroke scales with the shape.
#
# The script stops with a message for anything it cannot convert: a dashed
# stroke, a stroke that keeps its width when the drawing is scaled, a
# pattern, a gradient that repeats or reflects (spreadMethod) or has a focal
# point away from its centre, an embedded image, text that is not curves, a
# clip path, a mask, a filter.
#
# This script, the structs in data/ShapeData.h and the rasteriser must be
# changed together.

GRID = 16            # units per pixel in the data. All geometry below is in these units
SAMPLES = 16         # rows per pixel, for the check and the preview
NO_CONTROL = 0xFFFF  # control point of an edge that is a line
SVG_NS = '{http://www.w3.org/2000/svg}'
IDENTITY = (1.0, 0.0, 0.0, 1.0, 0.0, 0.0)
# The name of the element of a drawing that marks the origin of the shape
ORIGIN_MARKER = '_origin'
NUMBER = r'[+-]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?'
ERROR_COLOR = (255, 0, 255, 255)   # drawn in the preview where the edges disagree
ROUNDS = 40          # the most rounds of cutting at crossings


class ConvertError(Exception):
	pass


def fail(message):
	raise ConvertError(message)


def slugify(text):
	return re.sub(r'[\W_]+', '_', text.lower())


###
### Small geometry functions
###

def rnd(v):
	return int(math.floor(v + 0.5))


def rpt(p):
	return (rnd(p[0]), rnd(p[1]))


def cross(o, a, b):
	return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])


def dist(a, b):
	return math.hypot(a[0] - b[0], a[1] - b[1])


def lerp(a, b, t):
	return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)


# A matrix is (a, b, c, d, e, f) as in SVG: x' = a x + c y + e, y' = b x + d y + f
def mat_mul(m, n):
	# The matrix that applies n first and then m
	return (m[0] * n[0] + m[2] * n[1], m[1] * n[0] + m[3] * n[1],
		m[0] * n[2] + m[2] * n[3], m[1] * n[2] + m[3] * n[3],
		m[0] * n[4] + m[2] * n[5] + m[4], m[1] * n[4] + m[3] * n[5] + m[5])


def mat_point(m, p):
	return (m[0] * p[0] + m[2] * p[1] + m[4], m[1] * p[0] + m[3] * p[1] + m[5])


# The matrix that undoes m, or None if m makes every area flat
def mat_inverse(m):
	a, b, c, d, e, f = m
	det = a * d - b * c
	if abs(det) < 1e-12 * max(1e-12, abs(a * d) + abs(b * c)):
		return None
	return (d / det, -b / det, -c / det, a / det, (c * f - d * e) / det, (b * e - a * f) / det)


def quad_point(p0, c, p1, t):
	u = 1 - t
	return (u * u * p0[0] + 2 * u * t * c[0] + t * t * p1[0], u * u * p0[1] + 2 * u * t * c[1] + t * t * p1[1])


# Control point of the part of a quadratic curve from parameter ta to tb
def quad_part_control(p0, c, p1, ta, tb):
	w0 = (1 - ta) * (1 - tb)
	w1 = ta * (1 - tb) + tb * (1 - ta)
	w2 = ta * tb
	return (w0 * p0[0] + w1 * c[0] + w2 * p1[0], w0 * p0[1] + w1 * c[1] + w2 * p1[1])


def cubic_point(p0, p1, p2, p3, t):
	u = 1 - t
	a, b, c, d = u * u * u, 3 * u * u * t, 3 * u * t * t, t * t * t
	return (a * p0[0] + b * p1[0] + c * p2[0] + d * p3[0], a * p0[1] + b * p1[1] + c * p2[1] + d * p3[1])


def cubic_derivative(p0, p1, p2, p3, t):
	u = 1 - t
	a, b, c = 3 * u * u, 6 * u * t, 3 * t * t
	return (a * (p1[0] - p0[0]) + b * (p2[0] - p1[0]) + c * (p3[0] - p2[0]),
		a * (p1[1] - p0[1]) + b * (p2[1] - p1[1]) + c * (p3[1] - p2[1]))


# Real solutions of a t^2 + b t + c = 0
def solve_quadratic(a, b, c):
	if a == 0:
		return [] if b == 0 else [-c / b]
	disc = b * b - 4 * a * c
	if disc < 0:
		return []
	sq = math.sqrt(disc)
	q = -0.5 * (b + (sq if b >= 0 else -sq))
	if q == 0:
		return [0.0]
	return [q / a, c / q]


# True if a quadratic curve is so close to the line between its ends (a
# quarter of a unit) that it is stored as a line
def is_flat(p0, c, p1):
	dx, dy = p1[0] - p0[0], p1[1] - p0[1]
	len2 = dx * dx + dy * dy
	if len2 == 0:
		return False
	cr = dx * (c[1] - p0[1]) - dy * (c[0] - p0[0])
	if cr * cr > 0.25 * len2:
		return False
	dot = dx * (c[0] - p0[0]) + dy * (c[1] - p0[1])
	return 0 <= dot <= len2


# Points along a quadratic curve, closer to it than tol
def flatten_quad(p0, c, p1, tol):
	bend = math.hypot(p0[0] - 2 * c[0] + p1[0], p0[1] - 2 * c[1] + p1[1])
	n = max(1, int(math.ceil(math.sqrt(bend / (4 * tol)))))
	return [quad_point(p0, c, p1, i / n) for i in range(n + 1)]


def flatten_cubic(p0, p1, p2, p3, tol):
	bend = max(math.hypot(p0[0] - 2 * p1[0] + p2[0], p0[1] - 2 * p1[1] + p2[1]),
		math.hypot(p1[0] - 2 * p2[0] + p3[0], p1[1] - 2 * p2[1] + p3[1]))
	n = max(1, int(math.ceil(math.sqrt(0.75 * bend / tol))))
	return [cubic_point(p0, p1, p2, p3, i / n) for i in range(n + 1)]


def point_segment_distance(p, a, b):
	dx, dy = b[0] - a[0], b[1] - a[1]
	len2 = dx * dx + dy * dy
	if len2 == 0:
		return dist(p, a)
	t = ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / len2
	t = min(1.0, max(0.0, t))
	return math.hypot(p[0] - (a[0] + t * dx), p[1] - (a[1] + t * dy))


# The largest distance of any of the points from a line made of segments
def points_to_polyline(points, poly):
	worst = 0.0
	for p in points:
		best = min(point_segment_distance(p, poly[i], poly[i + 1]) for i in range(len(poly) - 1))
		worst = max(worst, best)
	return worst


# The smallest and largest value that one coordinate of a segment reaches.
# axis is 0 for x and 1 for y. A curve can reach further than its end points
# and less far than its control points
def seg_range(seg, axis):
	v = [p[axis] for p in seg[1:]]
	values = [v[0], v[-1]]
	if seg[0] == 'Q':
		d = v[0] - 2 * v[1] + v[2]
		if d != 0:
			t = (v[0] - v[1]) / d
			if 0 < t < 1:
				values.append(quad_point((v[0], 0), (v[1], 0), (v[2], 0), t)[0])
	elif seg[0] == 'C':
		# Where the derivative of the curve is 0
		a = -v[0] + 3 * v[1] - 3 * v[2] + v[3]
		b = 2 * (v[0] - 2 * v[1] + v[2])
		c = v[1] - v[0]
		for t in solve_quadratic(a, b, c):
			if 0 < t < 1:
				values.append(cubic_point((v[0], 0), (v[1], 0), (v[2], 0), (v[3], 0), t)[0])
	return min(values), max(values)


###
### Step 1: read the SVG file
###

# The outline of one element, in the coordinates of the element
class Outline:
	def __init__(self, scale, tolerance):
		self.scale = scale           # units per coordinate step of the element, for arcs
		self.tolerance = tolerance
		self.contours = []
		self.subpaths = []           # (segments, closed) as drawn, for strokes: an open one has no closing line
		self.current = []
		self.start = (0.0, 0.0)
		self.pos = (0.0, 0.0)

	def move_to(self, p):
		self.close()
		self.start = self.pos = p

	def line_to(self, p):
		if p != self.pos:
			self.current.append(('L', self.pos, p))
		self.pos = p

	def quad_to(self, c, p):
		self.current.append(('Q', self.pos, c, p))
		self.pos = p

	def cubic_to(self, c1, c2, p):
		self.current.append(('C', self.pos, c1, c2, p))
		self.pos = p

	# An arc of an ellipse as in the path command A, converted to cubic curves
	def arc_to(self, rx, ry, rotation, large, sweep, p):
		p0 = self.pos
		self.pos = p
		rx, ry = abs(rx), abs(ry)
		if p0 == p:
			return
		if rx == 0 or ry == 0:
			self.current.append(('L', p0, p))
			return
		phi = math.radians(rotation)
		cp, sp = math.cos(phi), math.sin(phi)
		dx2, dy2 = (p0[0] - p[0]) / 2, (p0[1] - p[1]) / 2
		x1 = cp * dx2 + sp * dy2
		y1 = -sp * dx2 + cp * dy2
		lam = x1 * x1 / (rx * rx) + y1 * y1 / (ry * ry)
		if lam > 1:
			rx *= math.sqrt(lam)
			ry *= math.sqrt(lam)
		num = rx * rx * ry * ry - rx * rx * y1 * y1 - ry * ry * x1 * x1
		den = rx * rx * y1 * y1 + ry * ry * x1 * x1
		coef = math.sqrt(max(0.0, num / den))
		if large == sweep:
			coef = -coef
		cxp = coef * rx * y1 / ry
		cyp = -coef * ry * x1 / rx
		cx = cp * cxp - sp * cyp + (p0[0] + p[0]) / 2
		cy = sp * cxp + cp * cyp + (p0[1] + p[1]) / 2
		th1 = math.atan2((y1 - cyp) / ry, (x1 - cxp) / rx)
		dth = math.atan2((-y1 - cyp) / ry, (-x1 - cxp) / rx) - th1
		if sweep and dth < 0:
			dth += 2 * math.pi
		elif not sweep and dth > 0:
			dth -= 2 * math.pi
		# Enough cubic curves that their distance from the arc is a tenth of the tolerance
		n = max(1, int(math.ceil(abs(dth) / (math.pi / 4) - 1e-9)))
		while True:
			quarter = abs(dth) / n / 4
			error = max(rx, ry) * self.scale * (2 / 27) * math.sin(quarter) ** 6 / math.cos(quarter) ** 2
			if error <= self.tolerance / 10 or n >= 256:
				break
			n *= 2

		def at(a):
			ca, sa = math.cos(a), math.sin(a)
			return ((cx + rx * ca * cp - ry * sa * sp, cy + rx * ca * sp + ry * sa * cp),
				(-rx * sa * cp - ry * ca * sp, -rx * sa * sp + ry * ca * cp))

		start = p0
		for i in range(n):
			a0 = th1 + dth * i / n
			a1 = th1 + dth * (i + 1) / n
			k = 4 / 3 * math.tan((a1 - a0) / 4)
			e0, d0 = at(a0)
			e1, d1 = at(a1)
			end = p if i == n - 1 else e1
			self.current.append(('C', start, (e0[0] + k * d0[0], e0[1] + k * d0[1]),
				(e1[0] - k * d1[0], e1[1] - k * d1[1]), end))
			start = end

	# Ends the outline that is being drawn. explicit is true if the drawing closes
	# it (the path command Z, or a closed element such as a rectangle). A fill
	# closes every outline; a stroke has caps at the ends of one that is not closed
	def close(self, explicit=False):
		if self.current:
			if not explicit:
				self.subpaths.append((list(self.current), False))
			if self.pos != self.start:
				self.current.append(('L', self.pos, self.start))
			if explicit:
				self.subpaths.append((list(self.current), True))
			self.contours.append(self.current)
			self.current = []
		self.pos = self.start

	# The closed outlines, with every point converted by the matrix
	def transformed(self, m):
		self.close()
		return [[(seg[0],) + tuple(mat_point(m, p) for p in seg[1:]) for seg in contour] for contour in self.contours]


class Scanner:
	number_re = re.compile(NUMBER)

	def __init__(self, text):
		self.text = text
		self.pos = 0

	def done(self):
		while self.pos < len(self.text) and self.text[self.pos] in ' \t\r\n,':
			self.pos += 1
		return self.pos >= len(self.text)

	def command(self):
		if self.done():
			fail('The path data ends too early')
		ch = self.text[self.pos]
		if ch.isalpha():
			self.pos += 1
			return ch
		return None

	def number(self):
		if self.done():
			fail('The path data ends too early')
		m = self.number_re.match(self.text, self.pos)
		if not m:
			fail('Path data: a number was expected at "%s"' % self.text[self.pos:self.pos + 12])
		self.pos = m.end()
		return float(m.group())

	def flag(self):
		if self.done() or self.text[self.pos] not in '01':
			fail('Path data: a flag (0 or 1) was expected in an arc')
		self.pos += 1
		return self.text[self.pos - 1] == '1'


def parse_path(d, outline):
	s = Scanner(d)
	cmd = None
	last_kind = None
	last_control = None
	while not s.done():
		letter = s.command()
		if letter is not None:
			cmd = letter
			if cmd in 'Zz':
				outline.close(True)
				last_kind = None
				continue
			if cmd not in 'MmLlHhVvCcSsQqTtAa':
				fail('Path data: unknown command "%s"' % cmd)
		elif cmd is None or cmd in 'Zz':
			fail('Path data: a command was expected')
		rel = cmd.islower()
		kind = cmd.upper()
		x0, y0 = outline.pos

		def point():
			x = s.number()
			y = s.number()
			return (x + x0, y + y0) if rel else (x, y)

		if kind == 'M':
			outline.move_to(point())
			cmd = 'l' if rel else 'L'
		elif kind == 'L':
			outline.line_to(point())
		elif kind == 'H':
			x = s.number()
			outline.line_to((x + x0 if rel else x, y0))
		elif kind == 'V':
			y = s.number()
			outline.line_to((x0, y + y0 if rel else y))
		elif kind == 'C':
			c1 = point()
			c2 = point()
			outline.cubic_to(c1, c2, point())
			last_control = c2
		elif kind == 'S':
			c1 = (2 * x0 - last_control[0], 2 * y0 - last_control[1]) if last_kind in ('C', 'S') else (x0, y0)
			c2 = point()
			outline.cubic_to(c1, c2, point())
			last_control = c2
		elif kind == 'Q':
			c = point()
			outline.quad_to(c, point())
			last_control = c
		elif kind == 'T':
			c = (2 * x0 - last_control[0], 2 * y0 - last_control[1]) if last_kind in ('Q', 'T') else (x0, y0)
			outline.quad_to(c, point())
			last_control = c
		elif kind == 'A':
			rx = s.number()
			ry = s.number()
			rotation = s.number()
			large = s.flag()
			sweep = s.flag()
			outline.arc_to(rx, ry, rotation, large, sweep, point())
		last_kind = kind


def parse_transform(text):
	m = IDENTITY
	for match in re.finditer(r'(\w+)\s*\(([^)]*)\)', text or ''):
		name = match.group(1)
		v = [float(x) for x in re.findall(NUMBER, match.group(2))]
		if name == 'matrix' and len(v) == 6:
			t = tuple(v)
		elif name == 'translate' and len(v) in (1, 2):
			t = (1, 0, 0, 1, v[0], v[1] if len(v) == 2 else 0)
		elif name == 'scale' and len(v) in (1, 2):
			t = (v[0], 0, 0, v[1] if len(v) == 2 else v[0], 0, 0)
		elif name == 'rotate' and len(v) in (1, 3):
			c, s = math.cos(math.radians(v[0])), math.sin(math.radians(v[0]))
			t = (c, s, -s, c, 0, 0)
			if len(v) == 3:
				t = mat_mul(mat_mul((1, 0, 0, 1, v[1], v[2]), t), (1, 0, 0, 1, -v[1], -v[2]))
		elif name == 'skewX' and len(v) == 1:
			t = (1, 0, math.tan(math.radians(v[0])), 1, 0, 0)
		elif name == 'skewY' and len(v) == 1:
			t = (1, math.tan(math.radians(v[0])), 0, 1, 0, 0)
		else:
			fail('Unknown transform "%s"' % match.group(0))
		m = mat_mul(m, t)
	return m


# A length without a unit, or in px
def parse_length(text, what):
	m = re.fullmatch(r'\s*(' + NUMBER + r')\s*(px)?\s*', text)
	if not m:
		fail('%s: "%s" is not a number of pixels' % (what, text))
	return float(m.group(1))


def parse_amount(text, what):
	text = text.strip()
	try:
		value = float(text[:-1]) / 100 if text.endswith('%') else float(text)
	except ValueError:
		fail('%s: "%s" is not a number' % (what, text))
	return min(1.0, max(0.0, value))


###
### Strokes: the outline of a stroke, which is then filled like any element
###

def seg_reverse(seg):
	return (seg[0],) + tuple(reversed(seg[1:]))


def seg_point(seg, t):
	if t <= 0:
		return seg[1]
	if t >= 1:
		return seg[-1]
	if seg[0] == 'L':
		return lerp(seg[1], seg[2], t)
	if seg[0] == 'Q':
		return quad_point(seg[1], seg[2], seg[3], t)
	return cubic_point(seg[1], seg[2], seg[3], seg[4], t)


# The direction of a segment at a parameter, as a vector of length 1, or None
# if the segment has no length
def seg_direction(seg, t):
	size = sum(dist(seg[i], seg[i + 1]) for i in range(1, len(seg) - 1))
	if size == 0:
		return None
	if seg[0] == 'L':
		d = (seg[2][0] - seg[1][0], seg[2][1] - seg[1][1])
	elif seg[0] == 'Q':
		p0, c, p1 = seg[1:]
		d = ((1 - t) * (c[0] - p0[0]) + t * (p1[0] - c[0]), (1 - t) * (c[1] - p0[1]) + t * (p1[1] - c[1]))
	else:
		d = cubic_derivative(seg[1], seg[2], seg[3], seg[4], t)
	n = math.hypot(d[0], d[1])
	if n < 1e-9 * size:
		# A control point lies on the end of the curve, so the curve has no speed
		# there: take the direction between two points close to it
		a = seg_point(seg, max(0.0, t - 1e-4))
		b = seg_point(seg, min(1.0, t + 1e-4))
		d = (b[0] - a[0], b[1] - a[1])
		n = math.hypot(d[0], d[1])
		if n == 0:
			return None
	return (d[0] / n, d[1] / n)


# The point at distance h from a point of a segment, at a right angle to the
# segment: on the side that the direction of the segment points to after a
# quarter turn from the x axis towards the y axis
def seg_offset_point(seg, t, h):
	p = seg_point(seg, t)
	d = seg_direction(seg, t)
	return (p[0] - h * d[1], p[1] + h * d[0])


# Draws the line at distance h from a segment, from the position of the pen
# (which is that line's start) to its end. For a curve the line is drawn as
# quadratic curves: n equal parts of the parameter, with the smallest n for
# which no part is further than tol from the exact line
def offset_segment(pen, seg, h, tol):
	if seg[0] == 'L':
		pen.line_to(seg_offset_point(seg, 1.0, h))
		return

	def part(ta, tb):
		a, b = seg_offset_point(seg, ta, h), seg_offset_point(seg, tb, h)
		da, db = seg_direction(seg, ta), seg_direction(seg, tb)
		samples = [seg_offset_point(seg, ta + (tb - ta) * k / 8, h) for k in range(1, 8)]
		crs = da[0] * db[1] - da[1] * db[0]
		dot = da[0] * db[0] + da[1] * db[1]
		ex, ey = b[0] - a[0], b[1] - a[1]
		# A curve whose control point is where the directions at the two ends meet.
		# It is used if the part turns by less than 60 degrees and that point lies
		# after the start and before the end
		if dot > 0.5 and abs(crs) > 1e-9:
			u = (ex * db[1] - ey * db[0]) / crs
			w = (ex * da[1] - ey * da[0]) / crs
			if u > 0 and w < 0:
				control = (a[0] + u * da[0], a[1] + u * da[1])
				if max(nearest_on_quad(a, control, b, s)[1] for s in samples) <= tol:
					return (control, b)
		if max(point_segment_distance(s, a, b) for s in samples) <= tol:
			return (None, b)
		return None

	n = 1
	while True:
		parts = []
		for i in range(n):
			found = part(i / n, (i + 1) / n)
			if found is None:
				if n < 64:
					break
				found = (None, seg_offset_point(seg, (i + 1) / n, h))
			parts.append(found)
		if len(parts) == n:
			break
		n += 1
	for control, end in parts:
		if control is None:
			pen.line_to(end)
		else:
			pen.quad_to(control, end)


# Draws the corner of one side of a stroke at the point p, where the direction
# changes from d0 to d1. The pen is at the end of the side before the corner
def stroke_join(pen, p, d0, d1, h, join, miter_limit, tol):
	q0 = (p[0] - h * d0[1], p[1] + h * d0[0])
	q1 = (p[0] - h * d1[1], p[1] + h * d1[0])
	crs = d0[0] * d1[1] - d0[1] * d1[0]
	dot = d0[0] * d1[0] + d0[1] * d1[1]
	if dist(q0, q1) <= tol / 4:
		# The two segments have the same direction here
		pen.line_to(q1)
	elif crs > 0:
		# This side is the inside of the corner. The line goes by the corner point
		# of the path, which keeps the outline in one piece; the part of it that
		# lies inside the stroke has no effect, because the outline is filled
		# wherever it winds around a point
		pen.line_to(p)
		pen.line_to(q1)
	elif join == 'round':
		pen.arc_to(h, h, 0, False, False, q1)
	elif join == 'miter' and dot > -1 + 1e-12 and math.sqrt(2 / (1 + dot)) <= miter_limit:
		k = h / (1 + dot)
		pen.line_to((p[0] - k * (d0[1] + d1[1]), p[1] + k * (d0[0] + d1[0])))
		pen.line_to(q1)
	else:
		pen.line_to(q1)


# Draws the end of a stroke at the point p, where the path ends with the
# direction d. The pen is at the end of one side and goes to the other side
def stroke_cap(pen, p, d, h, cap):
	q1 = (p[0] + h * d[1], p[1] - h * d[0])
	if cap == 'round':
		pen.arc_to(h, h, 0, False, False, q1)
	elif cap == 'square':
		pen.line_to((p[0] - h * d[1] + h * d[0], p[1] + h * d[0] + h * d[1]))
		pen.line_to((q1[0] + h * d[0], q1[1] + h * d[1]))
	pen.line_to(q1)


# Draws one side of a stroke: the lines at distance h from the segments, and
# the corners between them. The pen is at the start of the side
def stroke_side(pen, segs, closed, h, join, miter_limit, tol):
	for i, seg in enumerate(segs):
		offset_segment(pen, seg, h, tol)
		if i + 1 < len(segs) or closed:
			following = segs[(i + 1) % len(segs)]
			stroke_join(pen, seg[-1], seg_direction(seg, 1.0), seg_direction(following, 0.0), h, join, miter_limit, tol)


# The outline of the stroke of an element, in the coordinates of the element.
# The result is to be filled with the rule "nonzero": it can cross itself
# (on the inside of a corner, and where the stroke passes over itself).
# - A path that is not closed gives one outline: one side, the cap at the end,
#   the other side back to the start, and the cap at the start.
# - A closed path gives two outlines, one per side, that run in opposite
#   directions, so that the area inside the inner one is not filled.
# - A path without length gives nothing (SVG draws a dot for a round or square cap).
def stroke_outline(outline, width, cap, join, miter_limit):
	outline.close()
	pen = Outline(outline.scale, outline.tolerance)
	h = width / 2
	tol = outline.tolerance / (2 * outline.scale)
	for segs, closed in outline.subpaths:
		segs = [seg for seg in segs if seg_direction(seg, 0.0) is not None]
		if not segs:
			continue
		back = [seg_reverse(seg) for seg in reversed(segs)]
		pen.move_to(seg_offset_point(segs[0], 0.0, h))
		stroke_side(pen, segs, closed, h, join, miter_limit, tol)
		if closed:
			pen.close(True)
			pen.move_to(seg_offset_point(back[0], 0.0, h))
			stroke_side(pen, back, True, h, join, miter_limit, tol)
		else:
			stroke_cap(pen, segs[-1][-1], seg_direction(segs[-1], 1.0), h, cap)
			stroke_side(pen, back, False, h, join, miter_limit, tol)
			stroke_cap(pen, back[-1][-1], seg_direction(back[-1], 1.0), h, cap)
		pen.close(True)
	return pen


# A gradient: the fill of an element, or the fill of an area of the result.
# The gradient has its own coordinates, in which a linear gradient goes from
# x = 0 (position 0.0) to x = 1 (position 1.0), and a radial gradient is a
# circle of radius 1 around (0, 0), with position 0.0 at the centre and 1.0 on
# the circle. Before position 0.0 and after 1.0 the color stays as it is there
class GradientFill:
	__slots__ = ('kind', 'matrix', 'stops', 'key')

	def __init__(self, kind, matrix, stops):
		self.kind = kind            # 'linear' or 'radial'
		self.matrix = tuple(matrix) # from grid units of the drawing to the coordinates of the gradient
		# ((position, (r, g, b, a)), ...) in order of position. Each of r, g, b, a is 0.0 to 255.0,
		# and the color is not multiplied by its alpha
		self.stops = tuple((float(pos), tuple(float(v) for v in color)) for pos, color in stops)
		self.key = (kind, self.matrix, self.stops)

	def __eq__(self, other):
		return isinstance(other, GradientFill) and self.key == other.key

	def __hash__(self):
		return hash(self.key)

	def opaque(self):
		return all(rnd(color[3]) == 255 for pos, color in self.stops)

	# The position along the gradient (not limited to 0.0 - 1.0) of a point in grid units
	def position(self, p):
		x, y = mat_point(self.matrix, p)
		return x if self.kind == 'linear' else math.hypot(x, y)

	# The color (r, g, b, a) at a position along the gradient
	def color(self, t):
		stops = self.stops
		if t <= stops[0][0]:
			return stops[0][1]
		for i in range(1, len(stops)):
			if t < stops[i][0]:
				p0, c0 = stops[i - 1]
				p1, c1 = stops[i]
				k = (t - p0) / (p1 - p0)
				return tuple(a + (b - a) * k for a, b in zip(c0, c1))
		return stops[-1][1]

	def describe(self):
		return '%s gradient, %d stops' % (self.kind, len(self.stops))


# One filled area of the drawing: the fill of an element, or its stroke
class Element:
	def __init__(self, number, kind, contours, color, alpha, rule, problem=None, gradient=None):
		self.problem = problem    # why the element cannot be converted, or None
		self.number = number      # position in paint order, from 1
		self.kind = kind          # name of the SVG element, or 'stroke' for the stroke of one
		self.contours = contours  # closed outlines: lists of ('L', p0, p1), ('Q', p0, c, p1), ('C', p0, c1, c2, p1)
		self.color = color        # (r, g, b)
		self.alpha = alpha        # 0.0 to 1.0. It also applies to a gradient
		self.rule = rule          # 'evenodd' or 'nonzero'
		self.gradient = gradient  # a GradientFill in place of the color, or None


# The fill of an area: the elements that the area is inside, drawn over each
# other in paint order. inside has one true or false value per element. Returns
# a color (r, g, b, a), or a GradientFill if a gradient shows in the area.
# Stops if the result cannot be written as one color or one gradient
def composite(elements, inside):
	r = g = b = a = 0.0    # the color so far, multiplied by its alpha a (0.0 to 1.0)
	stops = None           # or the stops so far: [position, r, g, b, a], the same way
	source = None          # the element whose gradient the stops come from
	for flag, e in zip(inside, elements):
		if not flag:
			continue
		al = e.alpha
		if e.gradient is None:
			if stops is not None and al < 1:
				if len({round(st[4], 9) for st in stops}) > 1:
					fail('Element %d is partly transparent and lies over the gradient of element %d, whose stops differ in opacity. '
						'The result is not a gradient, so it cannot be converted' % (e.number, source.number))
				for st in stops:
					st[1] = e.color[0] * al + st[1] * (1 - al)
					st[2] = e.color[1] * al + st[2] * (1 - al)
					st[3] = e.color[2] * al + st[3] * (1 - al)
					st[4] = al + st[4] * (1 - al)
				continue
			if stops is not None:
				# An opaque element hides the gradient under it
				stops = None
				r = g = b = a = 0.0
			r = e.color[0] * al + r * (1 - al)
			g = e.color[1] * al + g * (1 - al)
			b = e.color[2] * al + b * (1 - al)
			a = al + a * (1 - al)
			continue
		own = [(pos, color, color[3] / 255 * al) for pos, color in e.gradient.stops]
		uniform = len({round(sa, 9) for pos, color, sa in own}) == 1
		opaque = all(sa >= 1 for pos, color, sa in own)
		if stops is not None and not opaque:
			fail('Element %d has a gradient that is partly transparent and lies over the gradient of element %d. '
				'Two gradients over each other cannot be converted' % (e.number, source.number))
		if a > 0 and not uniform:
			fail('Element %d has a gradient whose stops differ in opacity, and it lies over other elements. '
				'The result is not a gradient, so it cannot be converted' % e.number)
		# Each stop over the color below it. With one opacity for all stops, the color
		# between two stops of the result is the color that the drawing has there
		stops = [[pos, color[0] * sa + r * (1 - sa), color[1] * sa + g * (1 - sa), color[2] * sa + b * (1 - sa),
			sa + a * (1 - sa)] for pos, color, sa in own]
		source = e
		r = g = b = a = 0.0
	if stops is None:
		a8 = rnd(a * 255)
		return (0, 0, 0, 0) if a8 == 0 else (rnd(r / a), rnd(g / a), rnd(b / a), a8)
	colors = []
	for pos, sr, sg, sb, sa in stops:
		a8 = rnd(sa * 255)
		colors.append((pos, (0, 0, 0, 0) if a8 == 0 else (rnd(sr / sa), rnd(sg / sa), rnd(sb / sa), a8)))
	# A stop with alpha 0 has no color of its own: it takes the color of the stop next to
	# it, so that the color does not turn to black on the way to transparent
	for i, (pos, color) in enumerate(colors):
		if color[3] == 0:
			near = [c for p2, c in colors[i + 1:] + colors[:i][::-1] if c[3]]
			if near:
				colors[i] = (pos, near[0][:3] + (0,))
	if len({color for pos, color in colors}) == 1:
		return colors[0][1]
	return GradientFill(source.gradient.kind, source.gradient.matrix, colors)


INHERITED = ('fill', 'fill-rule', 'fill-opacity', 'stroke', 'stroke-width', 'stroke-opacity', 'stroke-linecap',
	'stroke-linejoin', 'stroke-miterlimit', 'stroke-dasharray', 'paint-order', 'visibility')
NOT_INHERITED = ('opacity', 'display', 'clip-path', 'mask', 'filter', 'vector-effect')
SHAPES = ('path', 'rect', 'circle', 'ellipse', 'polygon', 'polyline', 'line')
GROUPS = ('g', 'a')
IGNORED = ('defs', 'title', 'desc', 'metadata', 'linearGradient', 'radialGradient', 'pattern',
	'clipPath', 'mask', 'filter', 'symbol', 'marker')
GRADIENTS = ('linearGradient', 'radialGradient')
XLINK_HREF = '{http://www.w3.org/1999/xlink}href'


class Reader:
	def __init__(self, tolerance):
		self.tolerance = tolerance
		self.elements = []
		self.count = 0
		self.notes = []
		self.gradients = {}   # id -> <linearGradient> or <radialGradient> element
		self.markers = []     # the centre of each element named ORIGIN_MARKER, in grid units

	def note(self, text):
		if text not in self.notes:
			self.notes.append(text)

	def find_gradients(self, root):
		for el in root.iter():
			if el.tag in tuple(SVG_NS + name for name in GRADIENTS) and el.get('id'):
				self.gradients[el.get('id')] = el

	# The gradients that a gradient takes missing values from (href), itself first
	def gradient_chain(self, el):
		chain = []
		while el is not None and el not in chain:
			chain.append(el)
			ref = (el.get('href') or el.get(XLINK_HREF) or '').strip()
			el = self.gradients.get(ref[1:]) if ref.startswith('#') else None
		return chain

	# The fill of an element from a gradient of the drawing. Returns (gradient, color):
	# a GradientFill, or a color (r, g, b, a) where the gradient is one color, or
	# (None, None) where it draws nothing. outline is the element before its matrix
	def gradient_fill(self, el, outline, matrix, number):
		chain = self.gradient_chain(el)
		radial = el.tag == SVG_NS + 'radialGradient'

		def attr(name):
			for g in chain:
				if g.get(name) is not None:
					return g.get(name).strip()
			return None

		spread = attr('spreadMethod') or 'pad'
		if spread != 'pad':
			fail('Element %d has a gradient with spreadMethod "%s". Only gradients that keep their last color (pad) are converted' % (number, spread))
		units = attr('gradientUnits') or 'objectBoundingBox'
		if units not in ('objectBoundingBox', 'userSpaceOnUse'):
			fail('Element %d: unknown gradientUnits "%s"' % (number, units))

		def length(name, default):
			text = attr(name)
			if text is None:
				text = default
			if text.endswith('%'):
				if units == 'userSpaceOnUse':
					fail('Element %d has a gradient whose %s is a percentage of the drawing ("%s"). '
						'Give it as a number, or use gradientUnits="objectBoundingBox"' % (number, name, text))
				return float(text[:-1]) / 100
			return parse_length(text, name)

		stops = []
		for g in chain:
			found = [st for st in g if st.tag == SVG_NS + 'stop']
			if found:
				last = 0.0
				for st in found:
					style = {}
					for name in ('offset', 'stop-color', 'stop-opacity'):
						if name in st.attrib:
							style[name] = st.attrib[name].strip()
					for decl in st.get('style', '').split(';'):
						if ':' in decl:
							name, value = decl.split(':', 1)
							style[name.strip()] = value.strip()
					last = max(last, parse_amount(style.get('offset', '0'), 'offset'))
					try:
						rgb = ImageColor.getrgb(style.get('stop-color', 'black'))
					except ValueError:
						fail('Element %d: the stop color "%s" of its gradient is not a color that the script knows' % (number, style.get('stop-color')))
					opacity = parse_amount(style.get('stop-opacity', '1'), 'stop-opacity') * (rgb[3] / 255 if len(rgb) == 4 else 1.0)
					stops.append((last, (rgb[0], rgb[1], rgb[2], 255 * opacity)))
				break
		if not stops:
			return None, None
		last_color = tuple(rnd(v) for v in stops[-1][1])

		# From the coordinates of the gradient (see GradientFill) to those of the element
		if radial:
			cx, cy, radius = length('cx', '50%'), length('cy', '50%'), length('r', '50%')
			fx = length('fx', '%r' % cx) if attr('fx') is not None else cx
			fy = length('fy', '%r' % cy) if attr('fy') is not None else cy
			if math.hypot(fx - cx, fy - cy) > 1e-6 * max(1e-12, abs(radius)) or (attr('fr') is not None and length('fr', '0') > 0):
				fail('Element %d has a radial gradient with a focal point away from its centre (fx, fy, fr), which is not converted' % number)
			base = (radius, 0.0, 0.0, radius, cx, cy)
		else:
			x1, y1, x2, y2 = length('x1', '0%'), length('y1', '0%'), length('x2', '100%'), length('y2', '0%')
			dx, dy = x2 - x1, y2 - y1
			base = (dx, dy, -dy, dx, x1, y1)
		to_element = mat_mul(parse_transform(attr('gradientTransform')), base)
		if units == 'objectBoundingBox':
			xs, ys = [], []
			for contour in outline.transformed(IDENTITY):
				for seg in contour:
					if seg[0] == 'L':
						points = [seg[1], seg[2]]
					elif seg[0] == 'Q':
						points = flatten_quad(seg[1], seg[2], seg[3], self.tolerance / outline.scale)
					else:
						points = flatten_cubic(seg[1], seg[2], seg[3], seg[4], self.tolerance / outline.scale)
					xs += [q[0] for q in points]
					ys += [q[1] for q in points]
			if not xs or max(xs) == min(xs) or max(ys) == min(ys):
				return None, None
			to_element = mat_mul((max(xs) - min(xs), 0.0, 0.0, max(ys) - min(ys), min(xs), min(ys)), to_element)
		inverse = mat_inverse(mat_mul(matrix, to_element))
		# A gradient of no length or no radius is the color of its last stop
		if inverse is None or len({color for pos, color in stops}) == 1:
			return None, last_color
		return GradientFill('radial' if radial else 'linear', inverse, stops), None

	# True if the element is the marker of the origin. A drawing program can
	# change the id of an element (two elements with one name, or a character
	# that an id cannot have) and then writes the name in an attribute of its
	# own, such as serif:id, affinity:id or inkscape:label
	def is_marker(self, el):
		for name, value in el.attrib.items():
			if name.rsplit('}', 1)[-1] in ('id', 'label') and value.strip() == ORIGIN_MARKER:
				return True
		return False

	# Reads the marker of the origin: the centre of the box around the element,
	# or around all shapes in it if it is a group. The marker is not drawn, so
	# its fill, stroke and visibility are not read
	def read_marker(self, el, matrix):
		box = [math.inf, math.inf, -math.inf, -math.inf]

		def add(el, matrix):
			if not el.tag.startswith(SVG_NS):
				return
			tag = el.tag[len(SVG_NS):]
			matrix = mat_mul(matrix, parse_transform(el.get('transform')))
			if tag in GROUPS:
				for child in el:
					add(child, matrix)
			elif tag in SHAPES:
				o = self.outline(el, tag, matrix)
				for contour in (o.transformed(matrix) if o else []):
					for seg in contour:
						for axis in (0, 1):
							low, high = seg_range(seg, axis)
							box[axis] = min(box[axis], low)
							box[axis + 2] = max(box[axis + 2], high)

		add(el, matrix)
		if box[0] > box[2]:
			fail('The element "%s", which marks the origin, has no shape in it' % ORIGIN_MARKER)
		self.markers.append(((box[0] + box[2]) / 2, (box[1] + box[3]) / 2))

	# The outline of a shape element (one of SHAPES) in its own coordinates, or
	# None if the element has no size. matrix is used only for the size of the
	# steps of an arc
	def outline(self, el, tag, matrix):
		def num(name, default=0.0):
			return parse_length(el.get(name), name) if el.get(name) is not None else default

		scale = math.sqrt(max(matrix[0] ** 2 + matrix[1] ** 2, matrix[2] ** 2 + matrix[3] ** 2))
		o = Outline(scale, self.tolerance)
		if tag == 'path':
			parse_path(el.get('d', ''), o)
		elif tag == 'rect':
			x, y, w, h = num('x'), num('y'), num('width'), num('height')
			rx = num('rx', None)
			ry = num('ry', None)
			rx, ry = (ry if rx is None else rx), (rx if ry is None else ry)
			rx = min(abs(rx or 0.0), w / 2)
			ry = min(abs(ry or 0.0), h / 2)
			if w <= 0 or h <= 0:
				return None
			if rx == 0 or ry == 0:
				o.move_to((x, y))
				o.line_to((x + w, y))
				o.line_to((x + w, y + h))
				o.line_to((x, y + h))
			else:
				o.move_to((x + rx, y))
				o.line_to((x + w - rx, y))
				o.arc_to(rx, ry, 0, False, True, (x + w, y + ry))
				o.line_to((x + w, y + h - ry))
				o.arc_to(rx, ry, 0, False, True, (x + w - rx, y + h))
				o.line_to((x + rx, y + h))
				o.arc_to(rx, ry, 0, False, True, (x, y + h - ry))
				o.line_to((x, y + ry))
				o.arc_to(rx, ry, 0, False, True, (x + rx, y))
			o.close(True)
		elif tag in ('circle', 'ellipse'):
			cx, cy = num('cx'), num('cy')
			rx = num('r') if tag == 'circle' else num('rx')
			ry = rx if tag == 'circle' else num('ry')
			if rx <= 0 or ry <= 0:
				return None
			o.move_to((cx + rx, cy))
			o.arc_to(rx, ry, 0, False, True, (cx - rx, cy))
			o.arc_to(rx, ry, 0, False, True, (cx + rx, cy))
			o.close(True)
		elif tag == 'line':
			o.move_to((num('x1'), num('y1')))
			o.line_to((num('x2'), num('y2')))
		else:
			v = [float(x) for x in re.findall(NUMBER, el.get('points', ''))]
			for i in range(0, len(v) - 1, 2):
				if i == 0:
					o.move_to((v[0], v[1]))
				else:
					o.line_to((v[i], v[i + 1]))
			if tag == 'polygon':
				o.close(True)
		return o

	def walk(self, el, matrix, inherited, opacity):
		if not el.tag.startswith(SVG_NS):
			return   # an element of another program, not part of the drawing
		tag = el.tag[len(SVG_NS):]

		if self.is_marker(el):
			self.read_marker(el, matrix)
			return

		own = {}
		for name in INHERITED + NOT_INHERITED:
			if name in el.attrib:
				own[name] = el.attrib[name].strip()
		for decl in el.get('style', '').split(';'):
			if ':' in decl:
				name, value = decl.split(':', 1)
				own[name.strip()] = value.strip()
		style = dict(inherited)
		for name in INHERITED:
			if name in own and own[name] != 'inherit':
				style[name] = own[name]

		if tag in IGNORED or own.get('display') == 'none':
			return
		if tag == 'style':
			fail('The drawing has a style sheet (<style>), which is not read. Export it with styles on the elements')
		if tag not in SHAPES and tag not in GROUPS:
			what = {'image': 'an embedded image', 'text': 'text that is not converted to curves',
				'use': 'a <use> element', 'svg': 'an <svg> element inside the drawing'}.get(tag, 'a <%s> element' % tag)
			fail('The drawing has %s, which cannot be converted' % what)
		for name, what in (('clip-path', 'a clip path'), ('mask', 'a mask'), ('filter', 'a filter')):
			if own.get(name, 'none') != 'none':
				fail('The drawing uses %s, which cannot be converted' % what)

		matrix = mat_mul(matrix, parse_transform(el.get('transform')))
		own_opacity = parse_amount(own.get('opacity', '1'), 'opacity')

		if tag in GROUPS:
			if own_opacity < 1:
				self.note('A group has an opacity. It is applied to each element of the group, so where '
					'those elements overlap the result differs from the drawing')
			for child in el:
				self.walk(child, matrix, style, opacity * own_opacity)
			return

		self.count += 1
		number = self.count
		if style.get('visibility', 'visible') != 'visible':
			return

		fill = style.get('fill', 'black')
		if tag == 'line':
			fill = 'none'   # a line has no area
		has_fill = fill not in ('none', 'transparent')
		stroke = style.get('stroke', 'none')
		stroke_width = 0.0
		if stroke not in ('none', 'transparent'):
			stroke_width = parse_length(style.get('stroke-width', '1'), 'stroke-width')
		if stroke_width > 0:
			cap = style.get('stroke-linecap', 'butt')
			if cap not in ('butt', 'round', 'square'):
				fail('Element %d (<%s>): unknown stroke-linecap "%s"' % (number, tag, cap))
			join = style.get('stroke-linejoin', 'miter')
			if join not in ('miter', 'round', 'bevel'):
				fail('Element %d (<%s>) has a stroke with stroke-linejoin "%s". Only miter, round and bevel are converted' % (number, tag, join))
			try:
				miter_limit = float(style.get('stroke-miterlimit', '4'))
			except ValueError:
				fail('Element %d (<%s>): stroke-miterlimit "%s" is not a number' % (number, tag, style.get('stroke-miterlimit')))
			if miter_limit < 1:
				fail('Element %d (<%s>): stroke-miterlimit %g is less than 1' % (number, tag, miter_limit))
			dashes = style.get('stroke-dasharray', 'none')
			if dashes != 'none' and any(float(x) > 0 for x in re.findall(NUMBER, dashes)):
				fail('Element %d (<%s>) has a dashed stroke. Dashes are not converted: convert the stroke to curves in the drawing program' % (number, tag))
			if own.get('vector-effect', 'none') == 'non-scaling-stroke':
				fail('Element %d (<%s>) has a stroke that keeps its width when the drawing is scaled (vector-effect), which cannot be converted' % (number, tag))
		if not has_fill and stroke_width <= 0:
			return

		o = self.outline(el, tag, matrix)
		if o is None:
			return

		# The areas to fill, in paint order: (what, kind, paint, opacity, outline, rule)
		layers = []
		if has_fill:
			rule = style.get('fill-rule', 'nonzero')
			if rule not in ('nonzero', 'evenodd'):
				fail('Element %d: unknown fill-rule "%s"' % (number, rule))
			layers.append(('fill', tag, fill, style.get('fill-opacity', '1'), o, rule))
		if stroke_width > 0:
			layers.append(('stroke', 'stroke', stroke, style.get('stroke-opacity', '1'),
				stroke_outline(o, stroke_width, cap, join, miter_limit), 'nonzero'))
			# paint-order lists what is drawn first; what it does not list follows as fill, stroke, markers
			order = style.get('paint-order', 'normal').split()
			if 'stroke' in order and ('fill' not in order or order.index('stroke') < order.index('fill')):
				layers.reverse()

		for what, kind, paint, amount, outline, rule in layers:
			# A paint that cannot be converted stops the script only if the element is not left out
			problem = None
			rgb = (0, 0, 0)
			gradient_element = None
			if paint.startswith('url('):
				m = re.match(r'url\(\s*["\']?#([^"\')\s]+)["\']?\s*\)', paint)
				gradient_element = self.gradients.get(m.group(1)) if m else None
				if gradient_element is None:
					problem = 'Element %d (<%s>) has a %s (%s) that is a pattern or that the drawing does not define. Only gradients are converted' % (number, tag, what, paint)
			else:
				try:
					rgb = ImageColor.getrgb(paint)
				except ValueError:
					problem = 'Element %d (<%s>): the %s "%s" is not a color that the script knows' % (number, tag, what, paint)
			alpha = opacity * own_opacity * parse_amount(amount, what + '-opacity')
			if len(rgb) == 4:
				alpha *= rgb[3] / 255
			if alpha <= 0:
				continue
			contours = outline.transformed(matrix)
			gradient = None
			if gradient_element is not None and contours:
				# The position of a gradient is given by the outline of the element, also for its stroke
				gradient, color = self.gradient_fill(gradient_element, o, matrix, number)
				if gradient is None and color is None:
					continue   # a gradient without stops draws nothing
				if color is not None:
					rgb = color[:3]
					alpha *= color[3] / 255
					if alpha <= 0:
						continue
			if contours:
				self.elements.append(Element(number, kind, contours, rgb[:3], alpha, rule, problem, gradient))


# Returns the filled elements in paint order, in grid units, the size of the
# drawing in pixels (both after the scale option), the notes, the matrix from
# the coordinates of the drawing to grid units, and the centre of the element
# that marks the origin, in grid units, or None if the drawing has none
def read_svg(svg_path, scale, tolerance):
	try:
		root = ET.parse(svg_path).getroot()
	except ET.ParseError as e:
		fail('The file is not valid XML: %s' % e)
	if root.tag != SVG_NS + 'svg':
		fail('The file is not an SVG drawing')

	def size(name):
		text = root.get(name)
		if text is None or text.strip().endswith('%'):
			return None
		return parse_length(text, name)

	width, height = size('width'), size('height')
	box = [float(x) for x in re.findall(NUMBER, root.get('viewBox', ''))]
	if len(box) == 4 and box[2] > 0 and box[3] > 0:
		if width is None:
			width = box[2]
		if height is None:
			height = box[3]
		view = (width / box[2], 0, 0, height / box[3], -box[0] * width / box[2], -box[1] * height / box[3])
	elif width is not None and height is not None:
		view = IDENTITY
	else:
		fail('The drawing has no viewBox and no width and height in pixels')

	reader = Reader(tolerance)
	reader.find_gradients(root)
	matrix = mat_mul((GRID * scale, 0, 0, GRID * scale, 0, 0), view)
	# The root element is read as a group: its styles apply to everything in it
	root.tag = SVG_NS + 'g'
	root.attrib.pop('transform', None)
	reader.walk(root, matrix, {}, 1.0)
	if len(reader.markers) > 1:
		fail('The drawing has %d elements named "%s". Only one can mark the origin' % (len(reader.markers), ORIGIN_MARKER))
	marker = reader.markers[0] if reader.markers else None
	return reader.elements, width * scale, height * scale, reader.notes, matrix, marker


# True if the element is a rectangle that covers the drawing exactly
def is_background(element, width, height):
	if len(element.contours) != 1 or len(element.contours[0]) != 4:
		return False
	xs, ys = [], []
	for seg in element.contours[0]:
		if seg[0] != 'L' or (abs(seg[1][0] - seg[2][0]) > 0.01 and abs(seg[1][1] - seg[2][1]) > 0.01):
			return False
		xs.append(seg[1][0])
		ys.append(seg[1][1])
	limit = 0.05 * GRID
	return (abs(min(xs)) <= limit and abs(min(ys)) <= limit
		and abs(max(xs) - width * GRID) <= limit and abs(max(ys) - height * GRID) <= limit)


###
### Step 2: lines and quadratic curves, with every point on the grid
###

# A piece of an outline: a line or a quadratic curve between two points of the grid
class Piece:
	__slots__ = ('p0', 'p1', 'c', 'contrib', 'src', 't0', 't1', 'fresh', 'left', 'right')

	def __init__(self, p0, c, p1, contrib, src, t0, t1):
		self.p0 = p0
		self.p1 = p1
		self.c = c              # control point, or None for a line
		self.contrib = contrib  # [(element index, n)]: the outline of that element runs along this piece n times from p0 to p1 (negative: from p1 to p0)
		self.src = src          # index of the edge in "sources" that this is a part of, or -1
		self.t0 = t0            # the part of that edge, as parameters
		self.t1 = t1
		self.fresh = True       # not yet tested for crossings
		self.left = 0           # fill on each side, as seen on the display looking from p0 to p1
		self.right = 0


# Returns the pieces for a line or curve between two points of the grid:
# - none if it has no length;
# - a line if a curve is nearly straight;
# - two pieces if a curve turns by more than a right angle, cut at the point
#   where it bends most. Such a curve can go out and come back along nearly
#   the same line, so that its two sides lie on each other. As two pieces, the
#   sides are handled like any other two pieces that are close to each other;
# - otherwise the curve.
def make_parts(p0, c, p1, contrib, src, t0, t1):
	if p0 == p1:
		return []
	if c is None or is_flat(p0, c, p1):
		return [Piece(p0, None, p1, list(contrib), src, t0, t1)]
	ax, ay = c[0] - p0[0], c[1] - p0[1]
	bx, by = p1[0] - c[0], p1[1] - c[1]
	if ax * bx + ay * by < 0:
		ex, ey = bx - ax, by - ay
		t = -(ax * ex + ay * ey) / (ex * ex + ey * ey)
		tip = rpt(quad_point(p0, c, p1, t))
		c0, c1 = rpt(lerp(p0, c, t)), rpt(lerp(c, p1, t))
		result = []
		for q0, qc, q1 in ((p0, c0, tip), (tip, c1, p1)):
			if q0 != q1:
				result.append(Piece(q0, None if is_flat(q0, qc, q1) else qc, q1, list(contrib), -1, 0.0, 1.0))
		return result
	return [Piece(p0, c, p1, list(contrib), src, t0, t1)]


def piece_point(p, t):
	if p.c is None:
		return lerp(p.p0, p.p1, t)
	return quad_point(p.p0, p.c, p.p1, t)


def piece_tangent(p, t):
	if p.c is None:
		return (p.p1[0] - p.p0[0], p.p1[1] - p.p0[1])
	u = 1 - t
	return (u * (p.c[0] - p.p0[0]) + t * (p.p1[0] - p.c[0]), u * (p.c[1] - p.p0[1]) + t * (p.p1[1] - p.c[1]))


def piece_length(p):
	if p.c is None:
		return dist(p.p0, p.p1)
	return (dist(p.p0, p.p1) + dist(p.p0, p.c) + dist(p.c, p.p1)) / 2


def make_pieces(elements, tolerance):
	pieces = []
	sources = []

	def add(index, p0, c, p1):
		for piece in make_parts(p0, c, p1, [(index, 1)], len(sources), 0.0, 1.0):
			if piece.src >= 0:
				sources.append((piece.p0, piece.c, piece.p1))
			pieces.append(piece)

	for index, element in enumerate(elements):
		for contour in element.contours:
			for seg in contour:
				if seg[0] == 'L':
					add(index, rpt(seg[1]), None, rpt(seg[2]))
				elif seg[0] == 'Q':
					add(index, rpt(seg[1]), rpt(seg[2]), rpt(seg[3]))
				else:
					# A cubic curve in n equal parts of its parameter. The distance of one
					# quadratic curve from a cubic curve is at most sqrt(3)/36 of the length
					# below, and each part has 1/n^3 of that
					p0, p1, p2, p3 = seg[1:]
					d = math.hypot(p3[0] - 3 * p2[0] + 3 * p1[0] - p0[0], p3[1] - 3 * p2[1] + 3 * p1[1] - p0[1])
					n = max(1, int(math.ceil((math.sqrt(3) / 36 * d / tolerance) ** (1 / 3))))
					start = rpt(p0)
					for i in range(n):
						ta, tb = i / n, (i + 1) / n
						q0 = cubic_point(p0, p1, p2, p3, ta)
						q3 = cubic_point(p0, p1, p2, p3, tb)
						d0 = cubic_derivative(p0, p1, p2, p3, ta)
						d3 = cubic_derivative(p0, p1, p2, p3, tb)
						k = (tb - ta) / 3
						q1 = (q0[0] + k * d0[0], q0[1] + k * d0[1])
						q2 = (q3[0] - k * d3[0], q3[1] - k * d3[1])
						control = ((3 * (q1[0] + q2[0]) - q0[0] - q3[0]) / 4, (3 * (q1[1] + q2[1]) - q0[1] - q3[1]) / 4)
						end = rpt(p3) if i == n - 1 else rpt(q3)
						add(index, start, rpt(control), end)
						start = end
	return pieces, sources


# Pieces at the same position (the same two ends, and middles that are no
# further apart than "near") become one piece, which keeps the outlines of all
# of them. A piece that no outline is left on is removed
def merge_duplicates(pieces, near=1.0):
	groups = {}
	kept = []
	for p in pieces:
		key = (p.p0, p.p1) if p.p0 <= p.p1 else (p.p1, p.p0)
		mid = piece_point(p, 0.5)
		group = groups.setdefault(key, [])
		for q, qmid in group:
			if abs(mid[0] - qmid[0]) <= near and abs(mid[1] - qmid[1]) <= near:
				sign = 1 if q.p0 == p.p0 else -1
				q.contrib.extend((k, n * sign) for k, n in p.contrib)
				q.fresh = q.fresh or p.fresh
				break
		else:
			group.append((p, mid))
			kept.append(p)
	result = []
	for p in kept:
		net = {}
		for k, n in p.contrib:
			net[k] = net.get(k, 0) + n
		p.contrib = [(k, n) for k, n in sorted(net.items()) if n]
		if p.contrib:
			result.append(p)
	return result


###
### Step 3: find every crossing and cut the pieces there
###

# Each function returns a list of (t on a, t on b, point). A parameter is None
# where that piece must not be cut.

def line_line(a0, a1, b0, b1):
	d1 = cross(b0, b1, a0)
	d2 = cross(b0, b1, a1)
	d3 = cross(a0, a1, b0)
	d4 = cross(a0, a1, b1)

	def param(p, s0, s1):
		dx, dy = s1[0] - s0[0], s1[1] - s0[1]
		return ((p[0] - s0[0]) * dx + (p[1] - s0[1]) * dy) / (dx * dx + dy * dy)

	result = []
	if d1 == 0 and d2 == 0:
		# On one line: cut each at the ends of the other that are inside it
		for p in (b0, b1):
			t = param(p, a0, a1)
			if 0 < t < 1:
				result.append((t, None, p))
		for p in (a0, a1):
			t = param(p, b0, b1)
			if 0 < t < 1:
				result.append((None, t, p))
	elif ((d1 > 0) != (d2 > 0)) and d1 != 0 and d2 != 0 and ((d3 > 0) != (d4 > 0)) and d3 != 0 and d4 != 0:
		t = d1 / (d1 - d2)
		result.append((t, d3 / (d3 - d4), lerp(a0, a1, t)))
	else:
		# An end of one line on the inside of the other
		for d, p in ((d1, a0), (d2, a1)):
			if d == 0:
				t = param(p, b0, b1)
				if 0 < t < 1:
					result.append((None, t, p))
		for d, p in ((d3, b0), (d4, b1)):
			if d == 0:
				t = param(p, a0, a1)
				if 0 < t < 1:
					result.append((t, None, p))
	return result


def line_quad(l0, l1, q0, qc, q1):
	dx, dy = l1[0] - l0[0], l1[1] - l0[1]
	# Signed distance (times the length of the line) of the points of the curve from the line
	f0 = dx * (q0[1] - l0[1]) - dy * (q0[0] - l0[0])
	fc = dx * (qc[1] - l0[1]) - dy * (qc[0] - l0[0])
	f1 = dx * (q1[1] - l0[1]) - dy * (q1[0] - l0[0])
	len2 = dx * dx + dy * dy
	result = []
	for t in solve_quadratic(f0 - 2 * fc + f1, 2 * (fc - f0), f0):
		if -1e-9 <= t <= 1 + 1e-9:
			t = min(1.0, max(0.0, t))
			pt = quad_point(q0, qc, q1, t)
			s = ((pt[0] - l0[0]) * dx + (pt[1] - l0[1]) * dy) / len2
			if -1e-9 <= s <= 1 + 1e-9:
				result.append((min(1.0, max(0.0, s)), t, pt))
	return result


# Two quadratic curves, by halving the larger one until both parts are smaller
# than a quarter of a unit. Returns rows of hits, (t on a, t on b, point): the
# hits of one row follow each other along the curves, so a row is a length
# over which the curves are closer than about a quarter of a unit. Returns
# None if the curves lie on each other for most of their length
def quad_quad(a, b):
	hits = []
	stack = [(a[0], a[1], a[2], 0.0, 1.0, b[0], b[1], b[2], 0.0, 1.0)]
	count = 0
	while stack:
		count += 1
		if count > 20000:
			return None
		a0, ac, a1, ta0, ta1, b0, bc, b1, tb0, tb1 = stack.pop()
		ax0, ax1 = min(a0[0], ac[0], a1[0]), max(a0[0], ac[0], a1[0])
		bx0, bx1 = min(b0[0], bc[0], b1[0]), max(b0[0], bc[0], b1[0])
		if ax0 > bx1 or bx0 > ax1:
			continue
		ay0, ay1 = min(a0[1], ac[1], a1[1]), max(a0[1], ac[1], a1[1])
		by0, by1 = min(b0[1], bc[1], b1[1]), max(b0[1], bc[1], b1[1])
		if ay0 > by1 or by0 > ay1:
			continue
		sa = max(ax1 - ax0, ay1 - ay0)
		sb = max(bx1 - bx0, by1 - by0)
		if sa <= 0.25 and sb <= 0.25:
			hits.append(((ta0 + ta1) / 2, (tb0 + tb1) / 2,
				((max(ax0, bx0) + min(ax1, bx1)) / 2, (max(ay0, by0) + min(ay1, by1)) / 2)))
			continue
		if sa >= sb:
			m0 = lerp(a0, ac, 0.5)
			m1 = lerp(ac, a1, 0.5)
			mid = lerp(m0, m1, 0.5)
			tm = (ta0 + ta1) / 2
			stack.append((a0, m0, mid, ta0, tm, b0, bc, b1, tb0, tb1))
			stack.append((mid, m1, a1, tm, ta1, b0, bc, b1, tb0, tb1))
		else:
			m0 = lerp(b0, bc, 0.5)
			m1 = lerp(bc, b1, 0.5)
			mid = lerp(m0, m1, 0.5)
			tm = (tb0 + tb1) / 2
			stack.append((a0, ac, a1, ta0, ta1, b0, m0, mid, tb0, tm))
			stack.append((a0, ac, a1, ta0, ta1, mid, m1, b1, tm, tb1))
	hits.sort()
	rows = []
	for hit in hits:
		if rows and dist(rows[-1][-1][2], hit[2]) <= 1.0:
			rows[-1].append(hit)
		else:
			rows.append([hit])
	return rows


# True if curve b is on one side of curve a at some place of the row and on
# the other side at another place (by more than 0.05 unit each), which means
# that the curves cross inside the row
def crosses_in_row(a, b, row):
	positive = negative = False
	for k in range(9):
		t = row[0][0] + (row[-1][0] - row[0][0]) * k / 8
		q = quad_point(a[0], a[1], a[2], t)
		tb, d = nearest_on_quad(b[0], b[1], b[2], q)
		if d > 0.05:
			qb = quad_point(b[0], b[1], b[2], tb)
			u = 1 - t
			tx = u * (a[1][0] - a[0][0]) + t * (a[2][0] - a[1][0])
			ty = u * (a[1][1] - a[0][1]) + t * (a[2][1] - a[1][1])
			if tx * (qb[1] - q[1]) - ty * (qb[0] - q[0]) > 0:
				positive = True
			else:
				negative = True
	return positive and negative


# Where two quadratic curves must be cut, from the rows of hits:
# - A short row is one crossing, at its middle.
# - A long row is a length where the curves lie on each other or cross at a
#   very small angle. The curves are cut at both ends of it, and the parts
#   between the cuts then become one piece.
# - A row that starts at an end that the two curves share is the curves
#   leaving that end at a small angle. It is a crossing only if the curves
#   change sides inside it. They are then cut at the far end of the row.
#   Without this rule, two curves that leave a point at a small angle would be
#   cut again and again, each time a few units further on.
def quad_quad_cuts(a, b, shared):
	rows = quad_quad(a, b)
	if rows is None:
		return None
	result = []
	for row in rows:
		first_shared = any(dist(row[0][2], e) <= 1.5 for e in shared)
		last_shared = any(dist(row[-1][2], e) <= 1.5 for e in shared)
		if first_shared or last_shared:
			if first_shared != last_shared and dist(row[0][2], row[-1][2]) > 1.5 and crosses_in_row(a, b, row):
				result.append(row[-1] if first_shared else row[0])
		elif dist(row[0][2], row[-1][2]) > 2.0:
			result.append(row[0])
			result.append(row[-1])
		else:
			n = len(row)
			result.append((sum(h[0] for h in row) / n, sum(h[1] for h in row) / n,
				(sum(h[2][0] for h in row) / n, sum(h[2][1] for h in row) / n)))
	return result


# The parameter of the point of a quadratic curve that is nearest to p, and the distance
def nearest_on_quad(q0, qc, q1, p):
	best_t, best_d = 0.0, dist(q0, p)
	for i in range(1, 33):
		d = dist(quad_point(q0, qc, q1, i / 32), p)
		if d < best_d:
			best_t, best_d = i / 32, d
	lo, hi = max(0.0, best_t - 1 / 32), min(1.0, best_t + 1 / 32)
	for _ in range(40):
		m1 = lo + (hi - lo) / 3
		m2 = hi - (hi - lo) / 3
		if dist(quad_point(q0, qc, q1, m1), p) < dist(quad_point(q0, qc, q1, m2), p):
			hi = m2
		else:
			lo = m1
	t = (lo + hi) / 2
	return t, dist(quad_point(q0, qc, q1, t), p)


def piece_crossings(a, b, stats, shared):
	if a.c is None and b.c is None:
		return line_line(a.p0, a.p1, b.p0, b.p1)
	if a.c is None:
		return line_quad(a.p0, a.p1, b.p0, b.c, b.p1)
	if b.c is None:
		return [(t, s, pt) for s, t, pt in line_quad(b.p0, b.p1, a.p0, a.c, a.p1)]
	result = quad_quad_cuts((a.p0, a.c, a.p1), (b.p0, b.c, b.p1), shared)
	if result is None:
		# The curves lie on each other for some length: cut each where an end of the other is on it
		stats['overlapping'] += 1
		result = []
		for p in (b.p0, b.p1):
			t, d = nearest_on_quad(a.p0, a.c, a.p1, p)
			if d <= 0.75:
				result.append((t, None, p))
		for p in (a.p0, a.p1):
			t, d = nearest_on_quad(b.p0, b.c, b.p1, p)
			if d <= 0.75:
				result.append((None, t, p))
	return result


# The parameter of the point of a piece that is nearest to p, and the distance
def nearest_on_piece(piece, p):
	if piece.c is not None:
		return nearest_on_quad(piece.p0, piece.c, piece.p1, p)
	dx, dy = piece.p1[0] - piece.p0[0], piece.p1[1] - piece.p0[1]
	t = ((p[0] - piece.p0[0]) * dx + (p[1] - piece.p0[1]) * dy) / (dx * dx + dy * dy)
	t = min(1.0, max(0.0, t))
	return t, dist(lerp(piece.p0, piece.p1, t), p)


def piece_box(p):
	if p.c is None:
		return (min(p.p0[0], p.p1[0]), min(p.p0[1], p.p1[1]), max(p.p0[0], p.p1[0]), max(p.p0[1], p.p1[1]))
	return (min(p.p0[0], p.p1[0], p.c[0]), min(p.p0[1], p.p1[1], p.c[1]),
		max(p.p0[0], p.p1[0], p.c[0]), max(p.p0[1], p.p1[1], p.c[1]))


# Returns ({index of a piece: [(t, point of the grid)]}, [(point, point)]):
# where each piece must be cut, and which pairs of points must become one
# point. A piece is cut where another piece crosses it, and where an end of
# another piece is closer to it than "weld". The second rule makes outlines
# that lie on each other, or nearly, share their points, so that their parts
# become the same pieces. A cut that would be closer than 1.5 x "weld" to an
# end of the piece is not made: the two points become one instead. With weld_only,
# only the second rule is applied. With count_only, every pair is tested and
# only the number of crossings is returned
def find_crossings(pieces, stats, weld=0.0, count_only=False, weld_only=False):
	boxes = [piece_box(p) for p in pieces]
	order = sorted(range(len(pieces)), key=lambda i: boxes[i][0])
	cuts = {}
	merges = []
	found = 0
	for pos, i in enumerate(order):
		bi = boxes[i]
		a = pieces[i]
		for pos2 in range(pos + 1, len(order)):
			j = order[pos2]
			bj = boxes[j]
			if bj[0] > bi[2] + weld:
				break
			if bj[1] > bi[3] + weld or bj[3] < bi[1] - weld:
				continue
			b = pieces[j]
			if not (count_only or a.fresh or b.fresh):
				continue
			shared = [e for e in (a.p0, a.p1) if e == b.p0 or e == b.p1]
			found_here = [] if weld_only else piece_crossings(a, b, stats, shared)
			if weld and not count_only:
				for e in (b.p0, b.p1):
					if e not in shared and bi[0] - weld <= e[0] <= bi[2] + weld and bi[1] - weld <= e[1] <= bi[3] + weld:
						t, d = nearest_on_piece(a, e)
						if d <= weld:
							found_here.append((t, None, e))
				for e in (a.p0, a.p1):
					if e not in shared and bj[0] - weld <= e[0] <= bj[2] + weld and bj[1] - weld <= e[1] <= bj[3] + weld:
						t, d = nearest_on_piece(b, e)
						if d <= weld:
							found_here.append((None, t, e))
			for ta, tb, pt in found_here:
				# Two pieces that end in the same point always meet there
				if any(dist(pt, e) <= 1.5 for e in shared):
					continue
				# An end of one of the two pieces that is near the crossing is used as its
				# point. "Near" is one and a half times the distance of the other rule: with
				# the same distance, three points that are each near the line between the
				# other two are cut for ever
				v = None
				best = 1.5 * weld
				for e in (a.p0, a.p1, b.p0, b.p1):
					d = dist(pt, e)
					if d <= best:
						v, best = e, d
				existing = v is not None
				if v is None:
					v = rpt(pt)
				for piece, index, t in ((a, i, ta), (b, j, tb)):
					if t is None or v == piece.p0 or v == piece.p1:
						continue
					d0, d1 = dist(v, piece.p0), dist(v, piece.p1)
					if existing and min(d0, d1) <= 1.5 * weld:
						merges.append((v, piece.p0 if d0 <= d1 else piece.p1))
					elif 0 < t < 1:
						cuts.setdefault(index, []).append((t, v))
						found += 1
	return found if count_only else (cuts, merges)


def cut_piece(p, cuts):
	stops = [(0.0, p.p0)] + sorted(cuts) + [(1.0, p.p1)]
	result = []
	for k in range(len(stops) - 1):
		ta, va = stops[k]
		tb, vb = stops[k + 1]
		control = None
		if p.c is not None:
			control = rpt(quad_part_control(p.p0, p.c, p.p1, ta, tb))
		result.extend(make_parts(va, control, vb, p.contrib, p.src, p.t0 + (p.t1 - p.t0) * ta, p.t0 + (p.t1 - p.t0) * tb))
	return result


# Cuts until no piece crosses another. A cut moves a piece a little, because
# its new end is a point of the grid, so new crossings can appear: repeat
def resolve_crossings(pieces, stats, weld):
	pieces = merge_duplicates(pieces, weld)
	# First only the cuts at ends of other pieces, so that outlines that lie on
	# each other become the same pieces before crossings are looked for
	for weld_only in (True, False):
		for p in pieces:
			p.fresh = True
		for round_number in range(ROUNDS):
			cuts, merges = find_crossings(pieces, stats, weld, weld_only=weld_only)
			if not cuts and not merges:
				break
			stats['cuts'] += sum(len(c) for c in cuts.values())
			# Points that become one point: the smaller of the two is kept
			parent = {}

			def kept(v):
				while v in parent:
					v = parent[v]
				return v

			for u, w in merges:
				u, w = kept(u), kept(w)
				if u != w:
					parent[max(u, w)] = min(u, w)
			result = []
			for i, p in enumerate(pieces):
				p0, p1 = kept(p.p0), kept(p.p1)
				if p0 != p.p0 or p1 != p.p1:
					# A piece that was moved is not cut in this round: its cuts are found again
					result.extend(make_parts(p0, p.c, p1, p.contrib, p.src, p.t0, p.t1))
				elif i in cuts:
					result.extend(cut_piece(p, [(t, kept(v)) for t, v in cuts[i]]))
				else:
					p.fresh = False
					result.append(p)
			pieces = merge_duplicates(result, weld)
		else:
			stats['unfinished'] = True
	return pieces


# Removes each piece that is shorter than the minimum, the shortest first, by
# making its two ends one point
def collapse_short(pieces, min_length, stats, weld):
	while True:
		shortest = None
		best = min_length
		for p in pieces:
			length = piece_length(p)
			if length < best:
				shortest, best = p, length
		if shortest is None:
			return pieces
		a, b = shortest.p0, shortest.p1
		da = sum(1 for p in pieces if p.p0 == a or p.p1 == a)
		db = sum(1 for p in pieces if p.p0 == b or p.p1 == b)
		keep, drop = (a, b) if da >= db else (b, a)
		result = []
		for p in pieces:
			if p.p0 == drop or p.p1 == drop:
				result.extend(make_parts(keep if p.p0 == drop else p.p0, p.c, keep if p.p1 == drop else p.p1, p.contrib, p.src, p.t0, p.t1))
			else:
				result.append(p)
		pieces = merge_duplicates(result, weld)
		stats['collapsed'] += 1


###
### Step 4: the fill on each side of each piece
###

# The fill at a position is found from the number of times that the outline
# of each element goes around it. For each piece, a ray from a point on the
# piece itself is followed, and the outlines that it crosses are counted. The
# count is then known for both sides of the piece: they differ by the outlines
# on the piece. No position next to the piece is tested, so an area is found
# correctly however thin it is.
def classify(pieces, elements):
	fills = [(0, 0, 0, 0)]
	fill_index = {(0, 0, 0, 0): 0}
	memo = {}

	def fill_of(winding):
		key = tuple(sorted((k, n) for k, n in winding.items() if n))
		if key in memo:
			return memo[key]
		inside = []
		for index, element in enumerate(elements):
			n = winding.get(index, 0)
			inside.append(bool((n & 1) if element.rule == 'evenodd' else n))
		color = composite(elements, inside)
		if color not in fill_index:
			fill_index[color] = len(fills)
			fills.append(color)
		memo[key] = fill_index[color]
		return memo[key]

	# The pieces in coordinates turned by an angle, so that the ray is along x.
	# Each is cut into parts that go only up or only down
	frames = {}

	def frame(angle):
		if angle in frames:
			return frames[angle]
		ca, sa = math.cos(angle), math.sin(angle)

		def turn(p):
			return (p[0] * ca + p[1] * sa, -p[0] * sa + p[1] * ca)

		parts = []

		def add(a, c, b, index, t0, t1):
			if a[1] != b[1]:
				parts.append((min(a[1], b[1]), max(a[1], b[1]), 1 if b[1] > a[1] else -1, index, a, c, b, t0, t1))

		for index, p in enumerate(pieces):
			a, b = turn(p.p0), turn(p.p1)
			if p.c is None:
				add(a, None, b, index, 0.0, 1.0)
				continue
			c = turn(p.c)
			den = a[1] - 2 * c[1] + b[1]
			t = (a[1] - c[1]) / den if den != 0 else -1
			if 0 < t < 1:
				m = quad_point(a, c, b, t)
				add(a, lerp(a, c, t), m, index, 0.0, t)
				add(m, lerp(c, b, t), b, index, t, 1.0)
			else:
				add(a, c, b, index, 0.0, 1.0)
		frames[angle] = (turn, parts)
		return frames[angle]

	def part_x(a, c, b, y):
		if c is None:
			return a[0] + (y - a[1]) * (b[0] - a[0]) / (b[1] - a[1])
		t = None
		for r in solve_quadratic(a[1] - 2 * c[1] + b[1], 2 * (c[1] - a[1]), a[1] - y):
			if -1e-9 <= r <= 1 + 1e-9:
				t = min(1.0, max(0.0, r))
				break
		if t is None:
			t = 0.0 if abs(a[1] - y) < abs(b[1] - y) else 1.0
		return quad_point(a, c, b, t)[0]

	for index, p in enumerate(pieces):
		sample = None
		for angle in (1.0, 2.2):
			for t in (0.5, 0.35, 0.65):
				tangent = piece_tangent(p, t)
				turn, parts = frame(angle)
				tx, ty = turn(tangent)
				if abs(ty) > 1e-6 * math.hypot(tx, ty):
					sample = (turn(piece_point(p, t)), ty, parts, t)
					break
			if sample:
				break
		if sample is None:
			fail('A piece has no direction (internal error)')
		(mx, my), ty, parts, t = sample
		winding = {}
		for ymin, ymax, direction, other, a, c, b, t0, t1 in parts:
			# The part that the ray starts on is not crossed. A curve can be crossed
			# by the ray again in its other part
			if ymin <= my < ymax and not (other == index and t0 <= t <= t1) and part_x(a, c, b, my) > mx:
				for k, n in pieces[other].contrib:
					winding[k] = winding.get(k, 0) + n * direction
		# The ray starts on the side of the piece that it points to. From the other
		# side it would also cross the piece itself
		crossed = dict(winding)
		direction = 1 if ty > 0 else -1
		for k, n in p.contrib:
			crossed[k] = crossed.get(k, 0) + n * direction
		if ty > 0:
			p.left, p.right = fill_of(winding), fill_of(crossed)
		else:
			p.left, p.right = fill_of(crossed), fill_of(winding)
	return fills


###
### Step 6: simplify
###

# A chain is a row of pieces between the same two fills, joined at points that
# no other piece uses. Returns [(left, right, closed, [segment])], where a
# segment is (p0, control, p1, source, t0, t1, pieces) in the direction of the
# chain. "pieces" is the set of the indexes of the pieces that it is made of
def build_chains(pieces):
	ends = {}
	for i, p in enumerate(pieces):
		ends.setdefault(p.p0, []).append((i, True))
		ends.setdefault(p.p1, []).append((i, False))

	def passes(v):
		e = ends[v]
		if len(e) != 2 or e[0][0] == e[1][0]:
			return False
		(i, si), (j, sj) = e
		a, b = pieces[i], pieces[j]
		fa = (a.right, a.left) if si else (a.left, a.right)
		fb = (b.left, b.right) if sj else (b.right, b.left)
		return fa == fb

	visited = [False] * len(pieces)

	def follow(i, forward):
		chain = []
		first = i
		while True:
			visited[i] = True
			p = pieces[i]
			chain.append((i, forward))
			v = p.p1 if forward else p.p0
			if not passes(v):
				return chain, False
			(a, sa), (b, sb) = ends[v]
			i, forward = (b, sb) if a == i else (a, sa)
			if i == first:
				return chain, True

	chains = []
	for v, e in ends.items():
		if not passes(v):
			for i, at_start in e:
				if not visited[i]:
					chains.append(follow(i, at_start))
	for i in range(len(pieces)):
		if not visited[i]:
			chains.append(follow(i, True))

	result = []
	for chain, closed in chains:
		i, forward = chain[0]
		p = pieces[i]
		left, right = (p.left, p.right) if forward else (p.right, p.left)
		segs = []
		for i, forward in chain:
			p = pieces[i]
			if forward:
				segs.append((p.p0, p.c, p.p1, p.src, p.t0, p.t1, frozenset([i])))
			else:
				segs.append((p.p1, p.c, p.p0, p.src, p.t1, p.t0, frozenset([i])))
		result.append((left, right, closed, segs))
	return result


# Two neighbouring parts of one edge of the drawing become one piece again.
# A segment that has a piece in "frozen" is left as it is
def rejoin(segs, sources, frozen):
	out = [segs[0]]
	for s in segs[1:]:
		last = out[-1]
		if (last[3] >= 0 and last[3] == s[3] and abs(last[5] - s[4]) < 1e-9 and (last[5] - last[4]) * (s[5] - s[4]) > 0
				and last[0] != s[2] and not (last[6] & frozen) and not (s[6] & frozen)):
			s0, sc, s1 = sources[s[3]]
			control = None
			if sc is not None:
				control = rpt(quad_part_control(s0, sc, s1, last[4], s[5]))
				if is_flat(last[0], control, s[2]):
					control = None
			out[-1] = (last[0], control, s[2], s[3], last[4], s[5], last[6] | s[6])
		else:
			out.append(s)
	return out


def seg_start_tangent(s):
	if s[1] is not None and s[1] != s[0]:
		return (s[1][0] - s[0][0], s[1][1] - s[0][1])
	return (s[2][0] - s[0][0], s[2][1] - s[0][1])


def seg_end_tangent(s):
	if s[1] is not None and s[1] != s[2]:
		return (s[2][0] - s[1][0], s[2][1] - s[1][1])
	return (s[2][0] - s[0][0], s[2][1] - s[0][1])


def seg_points(s, n):
	if s[1] is None:
		return [lerp(s[0], s[2], i / n) for i in range(n + 1)]
	return [quad_point(s[0], s[1], s[2], i / n) for i in range(n + 1)]


# One line or one quadratic curve in place of a row of segments, or None if
# none is closer to the row than the tolerance. The curve keeps the two outer
# ends and the directions at those ends
def fit(run, line_tolerance, curve_tolerance):
	p0, p1 = run[0][0], run[-1][2]
	if p0 == p1:
		return None
	samples = [p0]
	for s in run:
		samples.extend(seg_points(s, 8)[1:])

	def error(candidate):
		return max(points_to_polyline(samples, candidate), points_to_polyline(candidate, samples))

	ids = frozenset().union(*(s[6] for s in run))
	if error([p0, p1]) <= line_tolerance:
		return (p0, None, p1, -1, 0.0, 1.0, ids)
	if curve_tolerance <= 0:
		return None
	t0 = seg_start_tangent(run[0])
	t1 = seg_end_tangent(run[-1])
	den = t0[0] * t1[1] - t0[1] * t1[0]
	if abs(den) < 1e-9 * math.hypot(*t0) * math.hypot(*t1):
		return None
	dx, dy = p1[0] - p0[0], p1[1] - p0[1]
	s = (dx * t1[1] - dy * t1[0]) / den
	u = (t0[0] * dy - t0[1] * dx) / den
	if s <= 0 or u <= 0:
		return None
	control = rpt((p0[0] + s * t0[0], p0[1] + s * t0[1]))
	if error([quad_point(p0, control, p1, i / 32) for i in range(33)]) > curve_tolerance:
		return None
	if is_flat(p0, control, p1):
		control = None
	return (p0, control, p1, -1, 0.0, 1.0, ids)


def join(segs, line_tolerance, curve_tolerance, corner_cos, frozen):
	def corner(a, b):
		if (a[6] & frozen) or (b[6] & frozen):
			return True
		ta, tb = seg_end_tangent(a), seg_start_tangent(b)
		la, lb = math.hypot(*ta), math.hypot(*tb)
		return la == 0 or lb == 0 or (ta[0] * tb[0] + ta[1] * tb[1]) < corner_cos * la * lb

	out = []
	i = 0
	while i < len(segs):
		best = None
		j = i + 1
		while j < len(segs) and not corner(segs[j - 1], segs[j]):
			candidate = fit(segs[i:j + 1], line_tolerance, curve_tolerance)
			if candidate is None:
				break
			best = (candidate, j)
			j += 1
		if best:
			out.append(best[0])
			i = best[1] + 1
		else:
			out.append(segs[i])
			i += 1
	return out


# Returns the new pieces and, for each, the set of the indexes of the pieces
# that it replaces. Pieces whose index is in "frozen" are not joined
def join_pieces(pieces, sources, join_tolerance, corner_angle, frozen):
	result = []
	origins = []
	corner_cos = math.cos(math.radians(corner_angle))
	for left, right, closed, segs in build_chains(pieces):
		segs = rejoin(segs, sources, frozen)
		# Lines that continue in one direction are always joined, within half a unit
		segs = join(segs, max(0.5, join_tolerance), join_tolerance, corner_cos, frozen)
		for p0, c, p1, src, t0, t1, ids in segs:
			piece = Piece(p0, c, p1, [], src, t0, t1)
			piece.left, piece.right = left, right
			result.append(piece)
			origins.append(ids)
	return result, origins


# Joining moves a piece a little, which can make it cross another piece. The
# pieces that a crossing piece was made of are then left as they were, and
# the joining is done again
def simplify(pieces, sources, join_tolerance, corner_angle, stats, weld):
	frozen = set()
	for attempt in range(8):
		result, origins = join_pieces(pieces, sources, join_tolerance, corner_angle, frozen)
		cuts, merges = find_crossings(result, stats, weld)
		crossing = set()
		for i in cuts:
			if len(origins[i]) > 1:
				crossing |= origins[i]
		if not crossing:
			break
		frozen |= crossing
	return result


###
### Step 7: check
###

# The direction from an end of a piece to the point of the piece at the
# distance r from that end
def leave_angle(p, at_start, r):
	v = p.p0 if at_start else p.p1
	far = p.p1 if at_start else p.p0
	if p.c is None:
		return math.atan2(far[1] - v[1], far[0] - v[0])
	lo, hi = 0.0, 1.0
	for _ in range(30):
		mid = (lo + hi) / 2
		q = piece_point(p, mid if at_start else 1 - mid)
		if dist(q, v) < r:
			lo = mid
		else:
			hi = mid
	q = piece_point(p, hi if at_start else 1 - hi)
	return math.atan2(q[1] - v[1], q[0] - v[0])


# Around every point, the area between two neighbouring pieces must have the
# same fill as seen from both. Returns the points where it does not.
# Pieces that leave the point less than three quarters of a unit apart are
# checked as one group, because two pieces can cross once more within a few
# units of a shared end without being cut there (see find_crossings): the
# group as a whole must change one fill into another
def check_points(pieces):
	ends = {}
	for p in pieces:
		ends.setdefault(p.p0, []).append((p, True))
		ends.setdefault(p.p1, []).append((p, False))
	bad = []
	for v, e in ends.items():
		r = 0.25 * min(dist(p.p0, p.p1) for p, _ in e)
		around = []
		for p, at_start in e:
			# Looking along the piece away from the point, with angles growing clockwise
			# on the display, the left side is toward smaller angles
			before, after = (p.left, p.right) if at_start else (p.right, p.left)
			around.append((leave_angle(p, at_start, r), before, after))
		around.sort()
		n = len(around)
		# True where a piece and the next one around the point are in one group
		together = [math.remainder(around[(i + 1) % n][0] - around[i][0], 2 * math.pi) % (2 * math.pi) * r <= 0.75
			for i in range(n)]
		if n > 1 and all(together):
			together[0] = False
		start = next((i + 1) % n for i in range(n) if not together[i]) if n > 1 else 0
		changes = []   # (fill before the group, fill after it)
		ok = True
		i = 0
		while i < n:
			counts = {}
			while True:
				_, before, after = around[(start + i) % n]
				counts[before] = counts.get(before, 0) - 1
				counts[after] = counts.get(after, 0) + 1
				i += 1
				if i >= n or not together[(start + i - 1) % n]:
					break
			net = sorted((c, f) for f, c in counts.items() if c)
			if len(net) == 2 and net[0][0] == -1 and net[1][0] == 1:
				changes.append((net[0][1], net[1][1]))
			elif net:
				ok = False
		for k in range(len(changes)):
			if changes[k][1] != changes[(k + 1) % len(changes)][0]:
				ok = False
		if not ok:
			bad.append(v)
	return bad


# The lines that sample rows cross. segments is a list of (a, b, payload).
# Returns, per sample row, [(x, down, payload)], where down is True if the
# segment goes from a to b downward
def row_crossings(segments, rows, rows_per_unit):
	result = [[] for _ in range(rows)]
	for a, b, payload in segments:
		if a[1] == b[1]:
			continue
		down = b[1] > a[1]
		ya, yb = (a[1], b[1]) if down else (b[1], a[1])
		k0 = max(0, int(math.ceil(ya * rows_per_unit - 0.5)))
		k1 = min(rows - 1, int(math.ceil(yb * rows_per_unit - 0.5)) - 1)
		slope = (b[0] - a[0]) / (b[1] - a[1])
		for k in range(k0, k1 + 1):
			y = (k + 0.5) / rows_per_unit
			result[k].append((a[0] + (y - a[1]) * slope, down, payload))
	return result


# The colors of a gradient for one line of pixels of a picture: a list with the
# color of each pixel multiplied by its alpha, and the same as bytes. inverse is
# the matrix from grid units of the picture to grid units of the drawing, or
# None if they are the same
def gradient_line(fill, line, width, inverse):
	pms = []
	for i in range(width):
		p = ((i + 0.5) * GRID, (line + 0.5) * GRID)
		if inverse is not None:
			p = mat_point(inverse, p)
		r, g, b, a = fill.color(fill.position(p))
		pms.append((r * a / 255, g * a / 255, b * a / 255, a))
	return pms, bytes(min(255, rnd(c)) for pm in pms for c in pm)


# Makes an image from rows of crossings. state_color is called for each
# crossing, from left to right, and returns the color to the right of it.
# Each row is 1/SAMPLES of a pixel high. Along a row the covered part of each
# pixel is calculated exactly, so the image is close to the exact covered area
# of each pixel, and a small move of an edge gives a small change of color.
# A color is (r, g, b, a) or a GradientFill; inverse is for gradients (see
# gradient_line)
def paint(rows, width, height, start_row, state_color, inverse=None):
	data = bytearray()
	partial = {}   # pixel -> [r, g, b, a] of the pixels that a row covers in part, as a sum over the rows
	premultiplied = {}
	gradient_lines = {}   # gradient -> the colors of the pixels of the current line of pixels
	error_area = 0.0   # area in pixels that was painted in ERROR_COLOR
	for number, crossings in enumerate(rows):
		row = bytearray(4 * width)
		base = (number // SAMPLES) * width
		if number % SAMPLES == 0:
			gradient_lines = {}
		crossings.sort(key=lambda c: c[0])
		crossings.append((width * GRID, False, None))
		color = start_row()
		at = 0.0
		for x, down, payload in crossings:
			x = min(float(width), max(0.0, x / GRID))
			if x > at and color is ERROR_COLOR:
				error_area += (x - at) / SAMPLES
			gradient = isinstance(color, GradientFill)
			if x > at and (gradient or color[3]):
				if gradient:
					# A gradient has one color per pixel: its color at the centre of the pixel
					if color not in gradient_lines:
						gradient_lines[color] = gradient_line(color, number // SAMPLES, width, inverse)
					pms, pm_bytes = gradient_lines[color]
				else:
					if color not in premultiplied:
						pm = tuple(c * color[3] / 255 for c in color[:3]) + (color[3],)
						premultiplied[color] = (pm, bytes(rnd(c) for c in pm))
					pm, pm_bytes = premultiplied[color]
				ia, ib = int(at), int(x)
				ends = []
				if ia == ib:
					ends.append((ia, x - at))
				else:
					if at > ia:
						ends.append((ia, ia + 1 - at))
						ia += 1
					if ib > ia:
						row[4 * ia:4 * ib] = pm_bytes[4 * ia:4 * ib] if gradient else pm_bytes * (ib - ia)
					if x > ib:
						ends.append((ib, x - ib))
				for i, part in ends:
					acc = partial.setdefault(base + i, [0.0, 0.0, 0.0, 0.0])
					if gradient:
						pm = pms[i]
					for k in range(4):
						acc[k] += pm[k] * part
			at = max(at, x)
			if payload is not None:
				color = state_color(down, payload)
		data.extend(row)
	# The rows of each pixel are averaged, then the partly covered pixels are added
	image = Image.frombytes('RGBa', (width, height * SAMPLES), bytes(data)).resize((width, height), Image.BOX)
	pixels = image.load()
	for index, acc in partial.items():
		x, y = index % width, index // width
		pixels[x, y] = tuple(min(255, rnd(c + a / SAMPLES)) for c, a in zip(pixels[x, y], acc))
	return image.convert('RGBA'), error_area


# The result as the rasteriser reads it: a table of how much of each fill is
# present, which every edge changes by moving its height from the fill on one
# of its sides to the fill on the other
def render_edges(pieces, fills, width, height, matrix=None):
	segments = []
	for p in pieces:
		a, c, b = p.p0, p.c, p.p1
		if matrix:
			a, b = mat_point(matrix, a), mat_point(matrix, b)
			c = mat_point(matrix, c) if c is not None else None
		points = [a, b] if c is None else flatten_quad(a, c, b, 0.02)
		mirrored = matrix is not None and matrix[0] * matrix[3] - matrix[1] * matrix[2] < 0
		sides = (p.right, p.left) if mirrored else (p.left, p.right)
		for i in range(len(points) - 1):
			segments.append((points[i], points[i + 1], sides))
	rows = row_crossings(segments, height * SAMPLES, SAMPLES / GRID)
	state = {'counts': {}}

	def start_row():
		state['counts'] = {0: 1}
		return fills[0]

	def state_color(down, sides):
		# Moving right across an edge that goes down, the right side is left behind
		leave, enter = (sides[1], sides[0]) if down else (sides[0], sides[1])
		counts = state['counts']
		counts[leave] = counts.get(leave, 0) - 1
		counts[enter] = counts.get(enter, 0) + 1
		present = [f for f, n in counts.items() if n]
		if len(present) == 1 and counts[present[0]] == 1:
			return fills[present[0]]
		return ERROR_COLOR

	return paint(rows, width, height, start_row, state_color, mat_inverse(matrix) if matrix else None)


# The drawing as the SVG file describes it, from the curves as they were read
def render_reference(elements, width, height):
	segments = []
	for index, element in enumerate(elements):
		for contour in element.contours:
			for seg in contour:
				if seg[0] == 'L':
					points = [seg[1], seg[2]]
				elif seg[0] == 'Q':
					points = flatten_quad(seg[1], seg[2], seg[3], 0.02)
				else:
					points = flatten_cubic(seg[1], seg[2], seg[3], seg[4], 0.02)
				for i in range(len(points) - 1):
					segments.append((points[i], points[i + 1], index))
	rows = row_crossings(segments, height * SAMPLES, SAMPLES / GRID)
	state = {'winding': {}}
	memo = {}

	def color():
		w = state['winding']
		key = tuple(bool((w.get(i, 0) & 1) if e.rule == 'evenodd' else w.get(i, 0)) for i, e in enumerate(elements))
		if key not in memo:
			memo[key] = composite(elements, key)
		return memo[key]

	def start_row():
		state['winding'] = {}
		return (0, 0, 0, 0)

	def state_color(down, index):
		w = state['winding']
		w[index] = w.get(index, 0) + (1 if down else -1)
		return color()

	return paint(rows, width, height, start_row, state_color)[0]


# The largest distance of a point on the edges of the result from the nearest
# outline of the drawing, and that point. It measures what converting the
# curves, the grid and the joining of curves changed. Distances above 8
# pixels are reported as 8
def outline_distance(pieces, elements):
	cell = 8 * GRID
	cells = {}
	for element in elements:
		for contour in element.contours:
			for seg in contour:
				if seg[0] == 'L':
					points = [seg[1], seg[2]]
				elif seg[0] == 'Q':
					points = flatten_quad(seg[1], seg[2], seg[3], 0.1)
				else:
					points = flatten_cubic(seg[1], seg[2], seg[3], seg[4], 0.1)
				for i in range(len(points) - 1):
					a, b = points[i], points[i + 1]
					for cx in range(int(min(a[0], b[0]) // cell), int(max(a[0], b[0]) // cell) + 1):
						for cy in range(int(min(a[1], b[1]) // cell), int(max(a[1], b[1]) // cell) + 1):
							cells.setdefault((cx, cy), []).append((a, b))
	worst, worst_at = 0.0, (0, 0)
	for p in pieces:
		for i in range(9):
			q = piece_point(p, i / 8)
			cx, cy = int(q[0] // cell), int(q[1] // cell)
			best = float(cell)
			for nx in (cx - 1, cx, cx + 1):
				for ny in (cy - 1, cy, cy + 1):
					for a, b in cells.get((nx, ny), ()):
						d = point_segment_distance(q, a, b)
						if d < best:
							best = d
			if best > worst:
				worst, worst_at = best, q
	return worst, worst_at


# Returns the largest difference of a color channel between two images, where
# it is, and the number of pixels that differ by more than the limit
def compare(a, b, limit=16):
	diff = ImageChops.difference(a.convert('RGBa'), b.convert('RGBa'))
	bands = diff.split()
	worst = bands[0]
	for band in bands[1:]:
		worst = ImageChops.lighter(worst, band)
	largest = worst.getextrema()[1]
	histogram = worst.histogram()
	over = sum(histogram[limit + 1:])
	where = None
	if largest:
		data = worst.tobytes()
		at = data.index(bytes([largest]))
		where = (at % worst.width, at // worst.width)
	return largest, where, over


###
### Step 8: write the header
###

# An estimate of the largest number of edges that one straight line crosses,
# from lines in 32 directions. A curve that turns back along the direction
# counts as two edges, as it does in the rasteriser
def max_active_edges(pieces):
	most = 0
	for step in range(32):
		angle = math.pi * step / 32
		ux, uy = math.cos(angle), math.sin(angle)
		events = []

		def add(a, b):
			events.append((min(a, b), 0))
			events.append((max(a, b), 1))

		for p in pieces:
			a = p.p0[0] * ux + p.p0[1] * uy
			b = p.p1[0] * ux + p.p1[1] * uy
			if p.c is None:
				add(a, b)
				continue
			c = p.c[0] * ux + p.c[1] * uy
			den = a - 2 * c + b
			t = (a - c) / den if den != 0 else -1
			if 0 < t < 1:
				m = (1 - t) * (1 - t) * a + 2 * t * (1 - t) * c + t * t * b
				add(a, m)
				add(m, b)
			else:
				add(a, b)
		events.sort()
		active = 0
		for _, kind in events:
			active += 1 if kind == 0 else -1
			most = max(most, active)
	return most


def write_header(name, source_name, pieces, fills, origin, width, height, origin_name):
	points = []
	point_index = {}

	def index_of(p):
		p = (p[0] - origin[0], p[1] - origin[1])
		if p not in point_index:
			point_index[p] = len(points)
			points.append(p)
		return point_index[p]

	edges = []
	for p in pieces:
		i0 = index_of(p.p0)
		i1 = index_of(p.p1)
		control = NO_CONTROL if p.c is None else index_of(p.c)
		edges.append((i0, i1, control, p.left, p.right))

	if len(points) >= NO_CONTROL or len(edges) > 0xFFFF:
		fail('The shape has %d points and %d edges. The data holds at most 65535 of each' % (len(points), len(edges)))
	if len(fills) > 256:
		fail('The shape has %d fills. The data holds at most 255' % (len(fills) - 1))
	for x, y in points:
		if not (-32768 <= x <= 32767 and -32768 <= y <= 32767):
			fail('A point is further than 2047 pixels from the origin. Use a smaller scale (option s-___)')

	lines = sum(1 for e in edges if e[2] == NO_CONTROL)
	curves = len(edges) - lines
	active = max_active_edges(pieces)
	gradients = [f for f in fills if isinstance(f, GradientFill)]
	stop_count = sum(len(g.stops) for g in gradients)
	for g in gradients:
		if len(g.stops) > 0xFFFF:
			fail('A gradient has %d stops. The data holds at most 65535' % len(g.stops))
	# 4 bytes per point, 8 per edge and per fill, 4 for the one layer, 44 for the ShapeData,
	# and 32 per gradient with 8 per stop (with a float_t of 4 bytes)
	flash = 4 * len(points) + 8 * len(edges) + 8 * len(fills) + 4 + 44 + 32 * len(gradients) + 8 * stop_count
	# What craft::Rasteriser allocates at first: 4 bytes per point, 4 bytes per piece (a
	# curve can become two pieces), 52 bytes for each edge that one line crosses (for two
	# more edges than the estimate and at least 8), 36 bytes for each straight part of
	# an edge in one line (for 8 more than that number of edges), and 8 bytes for the
	# one layer. It allocates more if a line has more straight parts, which a drawing
	# with many curves that are nearly level has. Each gradient takes 1024 bytes for
	# a table of 256 colors and 32 bytes for its position on the display
	capacity = max(8, active + 2)
	ram = 4 * len(points) + 4 * (lines + 2 * curves) + 52 * capacity + 36 * (capacity + 8) + 8 + 1056 * len(gradients)

	out = '#pragma once\n\n'
	out += '#include "data/ShapeData.h"\n\n'
	out += '// Made by extras/scripts/vector/svg_to_h.py from ' + source_name + '. Change the drawing and run the script again\n'
	out += '// Size %g x %g pixels. Origin: %s\n\n' % (width, height, origin_name)
	out += '// %d points: x, y in units of 1/%d pixel\n' % (len(points), GRID)
	out += 'static const craft::ShapePointData ' + name + '_points[] = {\n'
	for i in range(0, len(points), 8):
		out += '\t' + ' '.join('{ %d, %d },' % p for p in points[i:i + 8]) + '\n'
	out += '};\n\n'
	out += '// %d edges (%d lines, %d curves): first point, last point, control point (0xFFFF for a line),\n' % (len(edges), lines, curves)
	out += '// fill on the left, fill on the right. Left and right are as seen on the display when looking\n'
	out += '// from the first point to the last. Fill 0 is nothing\n'
	out += 'static const craft::ShapeEdgeData ' + name + '_edges[] = {\n'
	for i in range(0, len(edges), 4):
		out += '\t' + ' '.join('{ %d, %d, %s, %d, %d },' % (e[0], e[1], '0xFFFF' if e[2] == NO_CONTROL else str(e[2]), e[3], e[4])
			for e in edges[i:i + 4]) + '\n'
	out += '};\n\n'
	out += '// Layers: first edge, number of edges\n'
	out += 'static const craft::ShapeLayerData ' + name + '_layers[] = {\n'
	out += '\t{ 0, %d },\n' % len(edges)
	out += '};\n\n'
	def number(v):
		text = '%.9g' % v
		return text if ('.' in text or 'e' in text or 'n' in text) else text + '.0'

	for index, gradient in enumerate(gradients):
		out += '// Stops of gradient %d: position (0 to 65535), color as ARGB\n' % index
		out += 'static const craft::ShapeGradientStopData %s_gradient%d_stops[] = {\n' % (name, index)
		for pos, (r, g, b, a) in gradient.stops:
			out += '\t{ %d, 0x%02x%02x%02x%02x },\n' % (min(65535, max(0, rnd(pos * 65535))), rnd(a), rnd(r), rnd(g), rnd(b))
		out += '};\n\n'
	if gradients:
		out += '// %d gradients: the matrix (a, b, c, d, tx, ty) from a position in the shape, in pixels, to a\n' % len(gradients)
		out += '// position in the gradient, then the stops and their number. A linear gradient goes from x = 0\n'
		out += '// to x = 1 of its own positions. A radial gradient is a circle of radius 1 around (0, 0)\n'
		out += 'static const craft::ShapeGradientData ' + name + '_gradients[] = {\n'
		for index, gradient in enumerate(gradients):
			# From pixels of the shape to grid units of the drawing, then to the gradient
			m = mat_mul(gradient.matrix, (GRID, 0.0, 0.0, GRID, origin[0], origin[1]))
			out += '\t{ { %s }, %s_gradient%d_stops, %d },\n' % (', '.join(number(v) for v in m), name, index, len(gradient.stops))
		out += '};\n\n'
	out += '// %d fills and the unused entry 0: type (0 = solid color, 1 = linear gradient, 2 = radial gradient),\n' % (len(fills) - 1)
	out += '// opaque, index of the gradient, color as ARGB (of a solid color)\n'
	out += 'static const craft::ShapeFillData ' + name + '_fills[] = {\n'
	for fill in fills:
		if isinstance(fill, GradientFill):
			out += '\t{ %d, %d, %d, 0x00000000 },\n' % (1 if fill.kind == 'linear' else 2, 1 if fill.opaque() else 0, gradients.index(fill))
		else:
			r, g, b, a = fill
			out += '\t{ 0, %d, 0, 0x%02x%02x%02x%02x },\n' % (1 if a == 255 else 0, a, r, g, b)
	out += '};\n\n'
	xs = [p[0] for p in points] or [0]
	ys = [p[1] for p in points] or [0]
	out += 'static const craft::ShapeData ' + name + ' = {\n'
	out += '\t.x = %d,\n\t.y = %d,\n\t.x2 = %d,\n\t.y2 = %d,\n' % (min(xs), min(ys), max(xs), max(ys))
	out += '\t.maxActiveEdges = %d,\n' % active
	out += '\t.pointCount = %d,\n\t.frameCount = 1,\n' % len(points)
	out += '\t.edgeCount = %d,\n\t.layerCount = 1,\n\t.fillCount = %d,\n' % (len(edges), len(fills))
	out += '\t.points = ' + name + '_points,\n'
	out += '\t.edges = ' + name + '_edges,\n'
	out += '\t.layers = ' + name + '_layers,\n'
	out += '\t.fills = ' + name + '_fills,\n'
	out += '\t.gradientCount = %d,\n' % len(gradients)
	out += '\t.gradients = ' + (name + '_gradients' if gradients else 'nullptr') + ',\n'
	out += '};\n'
	summary = '%d points, %d edges (%d lines, %d curves), %d fills%s. Flash: %d bytes. RAM while displayed: about %d bytes' % (
		len(points), len(edges), lines, curves, len(fills) - 1,
		' (%d gradients)' % len(gradients) if gradients else '', flash, ram)
	return out, summary


###
### All steps
###

DEFAULTS = {'s': 1.0, 't': 0.05, 'j': 0.0, 'c': 15.0, 'm': 0.125, 'o': 'auto', 'x': ''}


def read_options(parts):
	options = dict(DEFAULTS)
	last = None
	for part in parts:
		m = re.fullmatch(r'([a-z])-(.*)', part)
		if m and m.group(1) in DEFAULTS:
			last = m.group(1)
			options[last] = m.group(2)
		elif m:
			fail('Unknown option "%s"' % part)
		elif last is not None:
			# A value with a decimal point was split at the point
			options[last] += '.' + part
	for key in ('s', 't', 'j', 'c', 'm'):
		try:
			options[key] = float(options[key])
		except ValueError:
			fail('Option %s-%s: the value is not a number' % (key, options[key]))
	if options['s'] <= 0 or options['t'] <= 0 or options['j'] < 0 or options['m'] < 0:
		fail('Options s and t must be more than 0, and j and m cannot be negative')
	# The origin: 'auto' (the element named ORIGIN_MARKER if the drawing has one,
	# or else the top left), 'topleft', 'centre', ORIGIN_MARKER (the drawing must
	# have the element) or a point (x, y) in the coordinates of the drawing
	if options['o'] == 'center':
		options['o'] = 'centre'
	if options['o'] not in ('auto', 'topleft', 'centre', ORIGIN_MARKER):
		m = re.fullmatch(r'(%s),(%s)' % (NUMBER, NUMBER), options['o'])
		if not m:
			fail('Option o-%s: use o-topleft, o-centre, o-%s or a point such as o-120,45.5' % (options['o'], ORIGIN_MARKER))
		options['o'] = (float(m.group(1)), float(m.group(2)))
	leave_out = set()
	for item in options['x'].split(','):
		if item == 'background' or item.isdigit():
			leave_out.add(item)
		elif item:
			fail('Option x-%s: use numbers of elements or "background"' % options['x'])
	options['x'] = leave_out
	return options


# Converts one drawing. Returns the text of the header, the preview image and
# the lines of the report
class Conversion:
	def __init__(self, svg_path, options):
		self.report = []
		scale = options['s']
		elements, width, height, notes, drawing_matrix, marker = read_svg(svg_path, scale, options['t'] * GRID)
		self.report.append('%d fills and strokes in paint order:' % len(elements))
		kept = []
		for position, e in enumerate(elements):
			left_out = str(e.number) in options['x']
			if position == 0 and 'background' in options['x'] and is_background(e, width, height):
				left_out = True
			self.report.append('  %2d  %-8s %s%s%s%s' % (e.number, e.kind,
				'not a color' if e.problem else e.gradient.describe() if e.gradient else '#%02x%02x%02x' % e.color,
				'' if e.alpha >= 1 else ' opacity %.2f' % e.alpha,
				' (background)' if is_background(e, width, height) else '',
				'  left out' if left_out else ''))
			if not left_out:
				kept.append(e)
		for note in notes:
			self.report.append('NOTE: ' + note)
		if 'background' in options['x'] and len(kept) == len(elements) - sum(1 for e in elements if str(e.number) in options['x']):
			self.report.append('NOTE: x-background: the first element is not a rectangle of the size of the viewBox, so it was kept')
		for e in kept:
			if e.problem:
				for line in self.report:
					print('  ' + line)
				fail(e.problem)
		if not kept:
			fail('The drawing has no fills and no strokes')
		self.elements = kept
		self.width = width
		self.height = height

		stats = {'cuts': 0, 'overlapping': 0, 'collapsed': 0, 'unfinished': False}
		pieces, self.sources = make_pieces(kept, options['t'] * GRID)
		converted = len(pieces)
		# Outlines that are closer to each other than this are made one. Two
		# conversions of the same curve can differ by the tolerance and the grid
		weld = options['t'] * GRID + 1.0
		pieces = resolve_crossings(pieces, stats, weld)
		pieces = collapse_short(pieces, options['m'] * GRID, stats, weld)
		cut = len(pieces)
		self.fills = classify(pieces, kept)
		pieces = [p for p in pieces if p.left != p.right]
		visible = len(pieces)
		pieces = simplify(pieces, self.sources, options['j'] * GRID, options['c'], stats, weld)
		self.pieces = pieces
		# Fills that no edge uses are left out of the table
		used = sorted({f for p in pieces for f in (p.left, p.right)} | {0})
		renumber = {old: new for new, old in enumerate(used)}
		self.fills = [self.fills[old] for old in used]
		for p in pieces:
			p.left, p.right = renumber[p.left], renumber[p.right]

		self.report.append('Edges: %d after curves were converted, %d after %d cuts, %d visible, %d after joining' % (
			converted, cut, stats['cuts'], visible, len(pieces)))
		if stats['collapsed']:
			self.report.append('%d edges shorter than %g pixels were removed' % (stats['collapsed'], options['m']))
		if stats['overlapping']:
			self.report.append('NOTE: %d pairs of curves lie on each other for some length' % stats['overlapping'])
		if stats['unfinished']:
			self.report.append('WARNING: crossings were still found after %d rounds of cutting' % ROUNDS)

		# Check
		self.problems = []
		left = find_crossings(pieces, stats, weld, count_only=True)
		if left:
			self.report.append('WARNING: %d crossings are left between edges of the result' % left)
		bad = check_points(pieces)
		if bad:
			self.problems.append('the fills around %d points do not agree, the first at (%.2f, %.2f) pixels' % (
				len(bad), bad[0][0] / GRID, bad[0][1] / GRID))
		w, h = int(math.ceil(width - 1e-6)), int(math.ceil(height - 1e-6))
		self.preview, wrong = render_edges(pieces, self.fills, w, h)
		self.wrong = wrong
		# Two edges that cross by less than the grid can leave a very thin area between them
		if wrong > 0.02:
			self.problems.append('the edges disagree about the fill in an area of %.2f pixels of the preview (drawn in magenta)' % wrong)
		elif wrong > 0:
			self.report.append('The edges disagree about the fill in an area of %.4f pixels (too small to see)' % wrong)
		self.reference = render_reference(kept, w, h)
		largest, where, over = compare(self.preview, self.reference)
		self.difference = largest
		self.report.append('Check against the drawing: largest difference of a pixel %d of 255%s, %d pixels differ by more than 16' % (
			largest, ' at (%d, %d)' % where if where else '', over))
		far, far_at = outline_distance(pieces, kept)
		self.distance = far / GRID
		self.report.append('Largest distance of an edge from the outlines of the drawing: %.3f pixels at (%.1f, %.1f)' % (
			far / GRID, far_at[0] / GRID, far_at[1] / GRID))

		xs = [q[0] for p in pieces for q in (p.p0, p.p1)]
		ys = [q[1] for p in pieces for q in (p.p0, p.p1)]
		if xs and (min(xs) < 0 or min(ys) < 0 or max(xs) > width * GRID + 0.5 or max(ys) > height * GRID + 0.5):
			self.report.append('NOTE: the drawing is larger than its viewBox. The shape has all of it; the preview shows the viewBox')

		# The origin, in grid units from the top left of the drawing
		choice = options['o']
		if choice == ORIGIN_MARKER and marker is None:
			fail('Option o-%s: the drawing has no element named "%s"' % (ORIGIN_MARKER, ORIGIN_MARKER))
		if choice in ('auto', ORIGIN_MARKER) and marker is not None:
			self.origin = rpt(marker)
			self.origin_name = 'the element "%s", at (%g, %g) pixels' % (
				ORIGIN_MARKER, self.origin[0] / GRID, self.origin[1] / GRID)
		elif choice == 'centre':
			self.origin = (rnd(width * GRID / 2), rnd(height * GRID / 2))
			self.origin_name = 'the centre'
		elif isinstance(choice, tuple):
			self.origin = rpt(mat_point(drawing_matrix, choice))
			self.origin_name = '(%g, %g) pixels' % (self.origin[0] / GRID, self.origin[1] / GRID)
		else:
			self.origin = (0, 0)
			self.origin_name = 'top left'
		if marker is not None:
			if choice in ('auto', ORIGIN_MARKER):
				self.report.append('Origin: ' + self.origin_name)
			else:
				self.report.append('NOTE: the drawing has an element named "%s", but option o gives the origin: %s' % (
					ORIGIN_MARKER, self.origin_name))
		elif choice != 'auto':
			self.report.append('Origin: ' + self.origin_name)

	def header(self, name, source_name):
		return write_header(name, source_name, self.pieces, self.fills, self.origin, self.width, self.height, self.origin_name)


# Process one SVG file. Options are read from the file name and from
# extra_options (a list such as ['s-2', 'o-centre']). If no output path is
# given, the header is saved next to the drawing. Returns True if it was saved
def processSvgFile(svg_path, output_path=None, extra_options=()):
	filename = path.basename(svg_path)
	fileparts = filename.split('.')
	name = slugify(fileparts.pop(0))
	fileparts.pop()
	print()
	print('Processing', name, '(vector)')
	try:
		options = read_options(fileparts + list(extra_options))
		conversion = Conversion(svg_path, options)
		for line in conversion.report:
			print('  ' + line)
		if output_path is None:
			output_path = path.join(path.dirname(svg_path), name + '.h')
		preview_path = path.join(path.dirname(output_path), 'preview.' + name + '.png')
		conversion.preview.save(preview_path)
		print('  Saved the preview as ' + preview_path)
		if conversion.problems:
			fail('The result is not valid: ' + '; '.join(conversion.problems))
		text, summary = conversion.header(name, filename)
		print('  ' + summary)
		with open(output_path, 'w') as outfile:
			outfile.write(text)
		print('  Saved as ' + output_path)
		return True
	except ConvertError as e:
		print('  ERROR: ' + str(e))
		print('  No header was written')
		return False


def processSvgFilesFromFolder(folder_path):
	for file in sorted(glob('*.svg', root_dir=folder_path)):
		processSvgFile(folder_path + '/' + file)


# If called directly (ignored if run by another script)
if __name__ == '__main__':
	if len(sys.argv) > 1:
		arguments = sys.argv[2:]
		output = None
		if arguments and not re.fullmatch(r'[a-z]-.*', arguments[0]):
			output = arguments.pop(0)
		sys.exit(0 if processSvgFile(sys.argv[1], output, arguments) else 1)
	else:
		# Process all files in the resources folder
		folder_path = path.normpath(path.join(path.dirname(path.abspath(__file__)), '../../../resources/'))
		processSvgFilesFromFolder(folder_path)
		# Wait before exit for user to read messages
		print()
		input("Press enter to close")
