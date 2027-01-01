// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/bitmap.h"

#include <bit>

namespace solidvnc::gui {

BitmapFormat::BitmapFormat(Size size) noexcept {
    header_.biSize = sizeof header_;
    header_.biWidth = size.width;
    header_.biHeight = -size.height;
    header_.biPlanes = 1;
    header_.biBitCount = 32;
    header_.biCompression = BI_RGB;
    if constexpr (std::endian::native == std::endian::big) {
        // Windows reads the lowest byte of each pixel first. Thus give the
        // position of each color, and do not change all pixels.
        header_.biCompression = BI_BITFIELDS;
        masks_[0] = 0x0000FF00;
        masks_[1] = 0x00FF0000;
        masks_[2] = 0xFF000000;
    }
}

void BitmapFormat::draw(CDC& dc, CPoint position, const Pixel* pixels, int left, int width) const {
    const auto rows = static_cast<UINT>(-header_.biHeight);
    SetDIBitsToDevice(dc, position.x, position.y, static_cast<DWORD>(width), rows, left, 0, 0, rows, pixels, info(),
                      DIB_RGB_COLORS);
}

HBITMAP BitmapFormat::make(CDC& dc, const Pixel* pixels) const {
    return CreateDIBitmap(dc, &header_, CBM_INIT, pixels, info(), DIB_RGB_COLORS);
}

}  // namespace solidvnc::gui
