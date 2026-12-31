// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include "solidvnc/base/geometry.h"
#include "viewer/options.h"

namespace solidvnc::viewer {

/**
 * Calculates where the remote picture is in the window.
 *
 * All positions in the window are relative to its top left corner.
 */
class ViewLayout {
public:
    /**
     * Calculate the layout again.
     * @param remote  The size of the remote picture.
     * @param window  The size of the area for the picture.
     * @param mode    How the picture fits in the area.
     */
    void update(Size remote, Size window, ScaleMode mode);

    /** Get the area of the picture. It is larger than the window if it needs scrolling. */
    const Rect& picture() const noexcept { return picture_; }

    /** Tell if the picture has a different size than the remote picture. */
    bool scaled() const noexcept {
        return picture_.width != remote_.width || picture_.height != remote_.height;
    }

    /** Get the scroll position. */
    Point scroll() const noexcept { return scroll_; }

    /** Get the last scroll position. It is 0, 0 if the full picture is visible. */
    Point maxScroll() const noexcept;

    /**
     * Move the picture.
     * @param position  The new scroll position. The function limits it.
     */
    void scrollTo(Point position);

    /**
     * Get the remote pixel at a position in the window.
     * @param position  The position. A position outside of the picture gives the nearest pixel.
     */
    Point toRemote(Point position) const noexcept;

    /**
     * Get the area of the window that shows a remote area.
     * @param area  The remote area.
     * @return The area with all pixels that the remote area has an effect on.
     */
    Rect toWindow(const Rect& area) const noexcept;

private:
    /** Put the picture in the middle, or at the scroll position. */
    void place();

    Size remote_;
    Size window_;
    Rect picture_;
    Point scroll_;
};

/**
 * Get the space for a picture, after the necessary scroll bars take their part.
 * @param picture  The size of the picture.
 * @param window   The size of the window, with the scroll bars.
 * @param bars     The width of a vertical bar and the height of a horizontal bar.
 */
Size sizeInsideBars(Size picture, Size window, Size bars) noexcept;

/**
 * Get the common area of two rectangles.
 * @param a  The first rectangle.
 * @param b  The second rectangle.
 */
Rect intersect(const Rect& a, const Rect& b) noexcept;

}  // namespace solidvnc::viewer
