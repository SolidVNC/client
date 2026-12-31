// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/cursor.h"

#include <algorithm>
#include <vector>

namespace solidvnc::gui {

HCURSOR makeCursor(const CursorImage& cursor) {
    // Windows 95 accepts only one size. Later versions also accept a larger size.
    const int width = std::max(cursor.size.width, GetSystemMetrics(SM_CXCURSOR));
    const int height = std::max(cursor.size.height, GetSystemMetrics(SM_CYCURSOR));

    // In the mask, a bit that is 1 shows the screen below the cursor. Each
    // row of the mask has a number of bytes that is a multiple of 2.
    const std::size_t stride = (static_cast<std::size_t>(width) + 15) / 16 * 2;
    std::vector<std::uint8_t> mask(stride * static_cast<std::size_t>(height), 0xFF);
    std::vector<Pixel> color(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    for (int y = 0; y < cursor.size.height; ++y) {
        for (int x = 0; x < cursor.size.width; ++x) {
            const Pixel pixel = cursor.pixels[static_cast<std::size_t>(y * cursor.size.width + x)];
            if (pixel >> 24 == 0) continue;
            const auto column = static_cast<std::size_t>(x);
            const auto row = static_cast<std::size_t>(y);
            mask[row * stride + column / 8] &= static_cast<std::uint8_t>(~(0x80U >> (column % 8)));
            color[row * static_cast<std::size_t>(width) + column] = pixel;
        }
    }

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;  // The first row is at the top.
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    CClientDC screen(CWnd::GetDesktopWindow());
    CBitmap maskBitmap;
    CBitmap colorBitmap;
    maskBitmap.CreateBitmap(width, height, 1, 1, mask.data());
    colorBitmap.Attach(CreateDIBitmap(screen, &info.bmiHeader, CBM_INIT, color.data(), &info, DIB_RGB_COLORS));

    ICONINFO icon{};
    icon.fIcon = FALSE;
    // The server sends the hotspot, thus it can be out of the picture.
    icon.xHotspot = static_cast<DWORD>(std::clamp(cursor.hotspot.x, 0, width - 1));
    icon.yHotspot = static_cast<DWORD>(std::clamp(cursor.hotspot.y, 0, height - 1));
    icon.hbmMask = maskBitmap;
    icon.hbmColor = colorBitmap;
    return CreateIconIndirect(&icon);
}

HCURSOR makeDotCursor() {
    // A white ring with a black center is visible on all colors.
    constexpr const char* kRows[] = {" ooo ", "oxxxo", "oxxxo", "oxxxo", " ooo "};
    constexpr int kSide = 5;
    CursorImage dot{{kSide, kSide}, {kSide / 2, kSide / 2}, {}};
    for (const char* row : kRows) {
        for (int x = 0; x < kSide; ++x) {
            dot.pixels.push_back(row[x] == ' ' ? 0 : row[x] == 'o' ? 0xFFFFFFFF : 0xFF000000);
        }
    }
    return makeCursor(dot);
}

}  // namespace solidvnc::gui
