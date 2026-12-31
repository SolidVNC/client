// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <cstdint>
#include <vector>

#include "solidvnc/base/framebuffer.h"

namespace solidvnc::viewer {

/**
 * Makes a larger or a smaller copy of a picture.
 *
 * Each new pixel is the weighted average of all of the pixels below it.
 * Thus small text stays readable, and thin lines do not go away. The class
 * keeps the weights, so that it can quickly draw a part again.
 * docs/benchmarks.md compares this method with others.
 */
class Scaler {
public:
    /**
     * Select the sizes. The function does nothing if they did not change.
     * @param source  The size of the original picture.
     * @param target  The size of the copy.
     */
    void setSizes(Size source, Size target);

    /**
     * Draw a part of the copy again.
     * @param source  The original picture. It must have the source size.
     * @param area    The area of the copy. It must be in the copy.
     */
    void draw(const Framebuffer& source, const Rect& area);

    /** Get the copy. */
    const Framebuffer& result() const noexcept { return result_; }

private:
    /** The original pixels that make one new pixel, on one axis. */
    struct Span {
        int first = 0;           ///< The first original pixel.
        int count = 0;           ///< The number of original pixels.
        std::size_t weight = 0;  ///< The index of the first weight.
    };

    /** The weights of one axis. */
    struct Axis {
        std::vector<Span> spans;             ///< One span for each new pixel.
        std::vector<std::uint32_t> weights;  ///< The weights of a span have the sum 256.

        /**
         * Calculate the weights.
         * @param source  The number of original pixels.
         * @param target  The number of new pixels.
         */
        void build(int source, int target);
    };

    Size source_;
    Axis horizontal_;
    Axis vertical_;
    Framebuffer result_;
    std::vector<std::uint32_t> redBlue_;  ///< The sums of one row, for red and blue.
    std::vector<std::uint32_t> green_;    ///< The sums of one row, for green.
    std::vector<Pixel> row_;              ///< One row after the vertical step.
};

}  // namespace solidvnc::viewer
