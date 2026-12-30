#pragma once

#include "Common.h"
#include "graphics/Color.h"

namespace craft {

    /**
     * @brief The value of ShapeEdgeData::control for an edge that is a straight line
     */
    #define CRAFTMICRO_SHAPE_NO_CONTROL 0xFFFF

    /**
     * @brief The number of units per pixel in the points of a shape
     */
    #define CRAFTMICRO_SHAPE_UNITS 16

    /**
     * @brief The kinds of fill (ShapeFillData::type)
     */
    enum class ShapeFillType {
        Solid = 0,  ///< One color
        Linear = 1, ///< A linear gradient
        Radial = 2, ///< A radial gradient. Its rings are circles or ellipses
    };

    /**
     * @brief A point of a shape
     */
    struct ShapePointData {
        /**
         * X coordinate in units of 1/16 pixel
         */
        int16_t x;
        /**
         * Y coordinate in units of 1/16 pixel
         */
        int16_t y;
    };

    /**
     * @brief An edge of a shape: a straight line or a quadratic curve between two points
     *
     * The edge names the fill on each of its sides. Left and right are the sides that a
     * person sees who stands on the display at p0 and faces p1. The y axis of the display
     * points down, so an edge that goes straight down has its left fill at larger x and
     * its right fill at smaller x.
     */
    struct ShapeEdgeData {
        /**
         * Index of the point where the edge starts
         */
        uint16_t p0;
        /**
         * Index of the point where the edge ends
         */
        uint16_t p1;
        /**
         * Index of the control point of a quadratic curve, or CRAFTMICRO_SHAPE_NO_CONTROL
         * for a straight line
         */
        uint16_t control;
        /**
         * Index of the fill on the left of the edge. 0 is nothing
         */
        uint8_t fillLeft;
        /**
         * Index of the fill on the right of the edge. 0 is nothing
         */
        uint8_t fillRight;
    };

    /**
     * @brief A layer of a shape: a group of edges
     *
     * Inside one layer, edges must not cross, and the edges around any position must
     * agree on the fill there. The areas of different layers can overlap: a higher layer
     * is drawn over a lower one.
     */
    struct ShapeLayerData {
        /**
         * Index of the first edge of the layer
         */
        uint16_t firstEdge;
        /**
         * The number of edges in the layer
         */
        uint16_t edgeCount;
    };

    /**
     * @brief A fill of a shape
     */
    struct ShapeFillData {
        /**
         * The kind of fill (see ShapeFillType)
         */
        uint8_t type;
        /**
         * 1 if every pixel of the fill has alpha 255, otherwise 0
         */
        uint8_t opaque;
        /**
         * Index of the gradient of a linear or radial fill in ShapeData::gradients.
         * Not used by a solid fill
         */
        uint16_t gradient;
        /**
         * The color of a solid fill, as ARGB. Not used by a gradient
         */
        color8888 color;
    };

    /**
     * @brief A stop of a gradient: the color at one position along the gradient
     */
    struct ShapeGradientStopData {
        /**
         * The position along the gradient: 0 is the start and 65535 is the end
         */
        uint16_t position;
        /**
         * The color at the position, as ARGB (not multiplied by its alpha)
         */
        color8888 color;
    };

    /**
     * @brief A gradient of a shape: where it lies in the shape, and its colors
     *
     * A gradient has positions of its own. A linear gradient starts at x = 0 and ends
     * at x = 1 of those positions, and y has no effect. A radial gradient starts at
     * (0, 0) and ends on the circle of radius 1 around it. The matrix converts a
     * position in the shape to a position in the gradient, so it sets where the gradient
     * starts and ends, its direction, and whether the rings of a radial gradient are
     * circles or ellipses. Before the start and after the end, the color is that of the
     * first and of the last stop.
     */
    struct ShapeGradientData {
        /**
         * The matrix from a position in the shape, in pixels, to a position in the
         * gradient: a, b, c, d, tx, ty as in Matrix (x' = a x + c y + tx, y' = b x + d y + ty)
         */
        float_t matrix[6];
        /**
         * The stops in order of position. Two stops at one position make a step in color
         */
        const ShapeGradientStopData* stops;
        /**
         * The number of stops. At least 1
         */
        uint16_t stopCount;
    };

    /**
     * @brief A vector shape: areas with straight and curved edges
     *
     * Made by extras/scripts/vector/svg_to_h.py from an SVG drawing, and drawn by
     * Rasteriser. The data is not changed while it is drawn, so it can be in flash.
     */
    struct ShapeData {
        /**
         * Left edge of the bounds of all points, in units of 1/16 pixel
         */
        int16_t x;
        /**
         * Top edge of the bounds of all points, in units of 1/16 pixel
         */
        int16_t y;
        /**
         * Right edge of the bounds of all points, in units of 1/16 pixel
         */
        int16_t x2;
        /**
         * Bottom edge of the bounds of all points, in units of 1/16 pixel
         */
        int16_t y2;
        /**
         * An estimate of the largest number of edges that one straight line crosses.
         * The rasteriser allocates memory for this many edges at first, and allocates
         * more if a line of the display needs it.
         */
        uint16_t maxActiveEdges;
        /**
         * The number of points in one point table
         */
        uint16_t pointCount;
        /**
         * The number of point tables that follow each other in points. Only the first
         * is used so far
         */
        uint16_t frameCount;
        /**
         * The number of edges
         */
        uint16_t edgeCount;
        /**
         * The number of layers
         */
        uint16_t layerCount;
        /**
         * The number of fills, including entry 0
         */
        uint16_t fillCount;
        /**
         * The points
         */
        const ShapePointData* points;
        /**
         * The edges, grouped by layer
         */
        const ShapeEdgeData* edges;
        /**
         * The layers in paint order, the lowest first
         */
        const ShapeLayerData* layers;
        /**
         * The fills. Entry 0 means nothing and its values are not used
         */
        const ShapeFillData* fills;
        /**
         * The number of gradients
         */
        uint16_t gradientCount;
        /**
         * The gradients that the fills use, or null if there are none
         */
        const ShapeGradientData* gradients;
    };

} // namespace craft
