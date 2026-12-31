// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <string_view>
#include <vector>

#include "solidvnc/base/framebuffer.h"

namespace solidvnc::viewer {

/** A position in a shape, or in a picture. */
struct VectorPoint {
    double x = 0;
    double y = 0;
};

/** Where a shape goes in a picture. */
struct ShapePlacement {
    double scale = 1;    ///< The number of pixels for one unit of the shape.
    VectorPoint origin;  ///< The position of the point 0,0 of the shape, in pixels.
};

/**
 * A shape from lines and curves, for logos and icons.
 *
 * It draws with smooth edges at each size, and it needs no function of the
 * operating system. Thus it looks the same on Windows 95 and on macOS.
 */
class VectorShape {
public:
    /**
     * Read a shape from the path data of an SVG file.
     * @param path  The data. It can have the commands M, L, H, V, C, Q, A
     *              and Z. The arcs must be parts of circles.
     * @throws std::invalid_argument  The data is not correct.
     */
    explicit VectorShape(std::string_view path);

    /**
     * Fill the shape. A hole must have the opposite direction.
     * @param target  The picture. The part of the shape that is outside is not drawn.
     * @param place   The size and the position.
     * @param color   The color.
     */
    void fill(Framebuffer& target, const ShapePlacement& place, Pixel color) const;

    /**
     * Draw the lines of the shape with round ends.
     * @param target  The picture. The part of the shape that is outside is not drawn.
     * @param place   The size and the position.
     * @param width   The width of the lines, in units of the shape.
     * @param color   The color.
     */
    void stroke(Framebuffer& target, const ShapePlacement& place, double width, Pixel color) const;

private:
    /** Points with straight lines between them. */
    using Line = std::vector<VectorPoint>;

    std::vector<Line> lines_;
};

}  // namespace solidvnc::viewer
