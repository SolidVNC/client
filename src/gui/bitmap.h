// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <afxwin.h>

#include "solidvnc/base/framebuffer.h"

namespace solidvnc::gui {

/** Describes pixels in the memory to Windows. The first row is at the top. */
class BitmapFormat {
public:
    /**
     * Describe pixels.
     * @param size  The size.
     */
    explicit BitmapFormat(Size size) noexcept;

    /** Get the description. It is valid while this object exists. */
    const BITMAPINFO* info() const noexcept { return reinterpret_cast<const BITMAPINFO*>(&header_); }

    /**
     * Draw all rows, but only a part of each row.
     * @param dc        The target.
     * @param position  The top left corner.
     * @param pixels    The first pixel of the first row.
     * @param left      The first column.
     * @param width     The number of columns.
     */
    void draw(CDC& dc, CPoint position, const Pixel* pixels, int left, int width) const;

    /**
     * Make a bitmap for the screen.
     * @param dc      The screen.
     * @param pixels  The first pixel of the first row.
     */
    HBITMAP make(CDC& dc, const Pixel* pixels) const;

private:
    // The masks must come immediately after the header.
    BITMAPINFOHEADER header_{};
    DWORD masks_[3]{};
};

}  // namespace solidvnc::gui
