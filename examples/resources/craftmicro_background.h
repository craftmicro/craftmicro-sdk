#pragma once

#include "data/ShapeData.h"

// Made by extras/scripts/vector/svg_to_h.py from craftmicro-background.svg. Change the drawing and run the script again
// Size 320 x 240 pixels. Origin: the centre

// 4 points: x, y in units of 1/16 pixel
static const craft::ShapePointData craftmicro_background_points[] = {
	{ -2560, -1920 }, { 2560, -1920 }, { 2560, 1920 }, { -2560, 1920 },
};

// 4 edges (4 lines, 0 curves): first point, last point, control point (0xFFFF for a line),
// fill on the left, fill on the right. Left and right are as seen on the display when looking
// from the first point to the last. Fill 0 is nothing
static const craft::ShapeEdgeData craftmicro_background_edges[] = {
	{ 0, 1, 0xFFFF, 0, 1 }, { 1, 2, 0xFFFF, 0, 1 }, { 2, 3, 0xFFFF, 0, 1 }, { 3, 0, 0xFFFF, 0, 1 },
};

// Layers: first edge, number of edges
static const craft::ShapeLayerData craftmicro_background_layers[] = {
	{ 0, 4 },
};

// Stops of gradient 0: position (0 to 65535), color as ARGB
static const craft::ShapeGradientStopData craftmicro_background_gradient0_stops[] = {
	{ 0, 0xff81776c },
	{ 37355, 0xff776e64 },
	{ 52428, 0xff625b52 },
	{ 65535, 0xff4e4841 },
};

// 1 gradients: the matrix (a, b, c, d, tx, ty) from a position in the shape, in pixels, to a
// position in the gradient, then the stops and their number. A linear gradient goes from x = 0
// to x = 1 of its own positions. A radial gradient is a circle of radius 1 around (0, 0)
static const craft::ShapeGradientData craftmicro_background_gradients[] = {
	{ { 0.0031250118, 0.0031250118, -0.00416666257, 0.00416666257, 0.00287965288, 0.00287866888 }, craftmicro_background_gradient0_stops, 4 },
};

// 1 fills and the unused entry 0: type (0 = solid color, 1 = linear gradient, 2 = radial gradient),
// opaque, index of the gradient, color as ARGB (of a solid color)
static const craft::ShapeFillData craftmicro_background_fills[] = {
	{ 0, 0, 0, 0x00000000 },
	{ 2, 1, 0, 0x00000000 },
};

static const craft::ShapeData craftmicro_background = {
	.x = -2560,
	.y = -1920,
	.x2 = 2560,
	.y2 = 1920,
	.maxActiveEdges = 3,
	.pointCount = 4,
	.frameCount = 1,
	.edgeCount = 4,
	.layerCount = 1,
	.fillCount = 2,
	.points = craftmicro_background_points,
	.edges = craftmicro_background_edges,
	.layers = craftmicro_background_layers,
	.fills = craftmicro_background_fills,
	.gradientCount = 1,
	.gradients = craftmicro_background_gradients,
};
