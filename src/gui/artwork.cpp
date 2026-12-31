// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/artwork.h"

#include <algorithm>
#include <array>

#include "viewer/vector_shape.h"

namespace solidvnc::gui {
namespace {

using viewer::VectorShape;

// The logo is a copy of logo/horizontal/solidvnc-horizontal-color.svg in the
// brand repository.
constexpr double kLogoWidth = 372;
constexpr double kLogoHeight = 96;
constexpr const char* kLogoScreen =
    "M10 5H86A8 8 0 0 1 94 13V67A8 8 0 0 1 86 75H10A8 8 0 0 1 2 67V13A8 8 0 0 1 10 5Z"
    "M24 81H72V91H24Z";
constexpr const char* kLogoLeftStroke = "M18 15L37 15L46 36.95L36.5 60.12Z";
constexpr const char* kLogoRightStroke = "M59 15L78 15L57.5 65L38.5 65Z";
constexpr viewer::VectorPoint kLogoTextOrigin{116, 62};
constexpr const char* kLogoText =
    "M19.36 0.8Q14.51 0.8 11.17 -0.51Q7.84 -1.81 5.79 -3.95Q3.73 -6.08 2.75 -8.61"
    "Q1.76 -11.15 1.6 -13.6H9.92Q10.03 -11.68 11.09 -9.92Q12.16 -8.16 14.29 -7.04"
    "Q16.43 -5.92 19.63 -5.92Q23.09 -5.92 24.77 -7.33Q26.45 -8.75 26.45 -11.04"
    "Q26.45 -13.23 24.99 -14.61Q23.52 -16 21.12 -16.8L15.09 -18.83Q12.21 -19.79 9.57 -21.2"
    "Q6.93 -22.61 5.23 -24.93Q3.52 -27.25 3.52 -30.88Q3.52 -34.61 5.41 -37.17"
    "Q7.31 -39.73 10.64 -41.07Q13.97 -42.4 18.29 -42.4Q23.84 -42.4 27.04 -40.53"
    "Q30.24 -38.67 31.71 -35.81Q33.17 -32.96 33.49 -29.87H25.17Q25.07 -31.36 24.35 -32.72"
    "Q23.63 -34.08 22.08 -34.93Q20.53 -35.79 17.92 -35.79Q14.99 -35.79 13.57 -34.56"
    "Q12.16 -33.33 12.16 -31.47Q12.16 -29.44 13.63 -28.21Q15.09 -26.99 17.55 -26.13"
    "L23.57 -24.11Q26.51 -23.15 29.12 -21.71Q31.73 -20.27 33.41 -17.89"
    "Q35.09 -15.52 35.09 -11.68Q35.09 -5.87 30.96 -2.53Q26.83 0.8 19.36 0.8ZM53.01 0.8"
    "Q45.07 0.8 41.15 -3.76Q37.23 -8.32 37.23 -16Q37.23 -23.68 41.15 -28.24"
    "Q45.07 -32.8 53.01 -32.8Q60.96 -32.8 64.88 -28.24Q68.8 -23.68 68.8 -16"
    "Q68.8 -8.32 64.88 -3.76Q60.96 0.8 53.01 0.8ZM53.01 -4.96Q56.53 -4.96 58.19 -7.73"
    "Q59.84 -10.51 59.84 -16.05Q59.84 -21.55 58.19 -24.29Q56.53 -27.04 53.01 -27.04"
    "Q49.49 -27.04 47.84 -24.29Q46.19 -21.55 46.19 -16.05Q46.19 -10.51 47.84 -7.73"
    "Q49.49 -4.96 53.01 -4.96ZM75.25 0Q73.76 -1.71 73.15 -3.87Q72.53 -6.03 72.53 -9.55V-42.67"
    "H81.17V-10.45Q81.17 -6.4 82.08 -4.13Q82.99 -1.87 84.48 -0.32V0ZM87.47 0V-32H96.11V0Z"
    "M91.79 -35.68Q89.49 -35.68 88.32 -36.88Q87.15 -38.08 87.15 -40Q87.15 -41.92 88.32 -43.12"
    "Q89.49 -44.32 91.79 -44.32Q94.08 -44.32 95.25 -43.12Q96.43 -41.92 96.43 -40"
    "Q96.43 -38.08 95.25 -36.88Q94.08 -35.68 91.79 -35.68ZM112.75 0.64Q108.37 0.64 105.55 -1.52"
    "Q102.72 -3.68 101.33 -7.47Q99.95 -11.25 99.95 -16.05Q99.95 -21.01 101.36 -24.75"
    "Q102.77 -28.48 105.63 -30.56Q108.48 -32.64 112.75 -32.64Q115.89 -32.64 117.89 -31.52"
    "Q119.89 -30.4 121.07 -28.48H122.35V-42.67H130.99V0H122.99V-4.16H121.71"
    "Q120.59 -2.13 118.45 -0.75Q116.32 0.64 112.75 0.64ZM115.2 -5.44Q118.45 -5.44 120.4 -8.29"
    "Q122.35 -11.15 122.35 -16Q122.35 -20.91 120.4 -23.73Q118.45 -26.56 115.2 -26.56"
    "Q112.27 -26.56 110.59 -23.92Q108.91 -21.28 108.91 -16Q108.91 -10.72 110.59 -8.08"
    "Q112.27 -5.44 115.2 -5.44ZM145.97 0 133.44 -41.28V-41.6H142.51L152.64 -7.68H153.92"
    "L163.95 -41.6H172.59V-41.28L160.05 0ZM175.15 0V-41.6H190.61L203.52 -7.04H204.8V-41.6"
    "H212.91V0H197.33L184.48 -34.56H183.25V0ZM235.68 0.8Q226.61 0.8 221.63 -4.91"
    "Q216.64 -10.61 216.64 -20.8Q216.64 -30.88 221.55 -36.64Q226.45 -42.4 235.63 -42.4"
    "Q241.12 -42.4 245.01 -40.35Q248.91 -38.29 251.09 -34.67Q253.28 -31.04 253.65 -26.35H244.75"
    "Q244.32 -30.72 241.92 -33.2Q239.52 -35.68 235.68 -35.68Q230.83 -35.68 228.37 -31.79"
    "Q225.92 -27.89 225.92 -20.75Q225.92 -13.33 228.45 -9.63Q230.99 -5.92 235.63 -5.92"
    "Q239.63 -5.92 242 -8.48Q244.37 -11.04 244.75 -15.25H253.65Q253.28 -10.56 251.09 -6.93"
    "Q248.91 -3.31 245.04 -1.25Q241.17 0.8 235.68 0.8Z";

constexpr Pixel kNavy = 0x17215C;
constexpr Pixel kWhite = 0xFFFFFF;
constexpr Pixel kCoral = 0xFF7A59;

/** The side of the square in which each icon has its lines. */
constexpr double kIconSide = 24;
constexpr double kIconLine = 1.5;

/** The lines of the icons, in the sequence of the Icon type. */
constexpr std::array<const char*, static_cast<std::size_t>(Icon::Count)> kIcons{
    "M3 4H21V16H3ZM12 16V20M8 20H16",                                          // Computer
    "M3 5.5H9L11 8H21V19H3Z",                                                  // Group
    "M4 4H10V10H4ZM14 4H20V10H14ZM4 14H10V20H4ZM14 14H20V20H14Z",              // Grid
    "M12 3A9 9 0 1 1 11.9 3ZM12 7V12L15.5 14",                                 // Clock
    "M3 7H13M17 7H21M15 5A2 2 0 1 1 14.9 5ZM3 17H7M11 17H21M9 15A2 2 0 1 1 8.9 15Z",  // Options
    "M12 3A9 9 0 1 1 11.9 3ZM12 11V16.5M12 7.5V7.6",                           // Info
    "M2 12Q7 5.5 12 5.5Q17 5.5 22 12Q17 18.5 12 18.5Q7 18.5 2 12ZM12 9A3 3 0 1 1 11.9 9Z",  // Eye
    "M5 11H19V20H5ZM8 11V8A4 4 0 0 1 16 8V11M12 14.5V16.5",                    // Lock
    "M12 3.5A4 4 0 1 1 11.9 3.5ZM4 21A8 8 0 0 1 20 21",                        // Person
    "M3 6H21M3 12H21M3 18H21",                                                 // Menu
    "M8 11L16 7M8 13L16 17M6 10A2 2 0 1 1 5.9 10ZM18 4A2 2 0 1 1 17.9 4ZM18 16A2 2 0 1 1 17.9 16Z",  // Share
    "M12 4L22 20H2ZM12 10V14.5M12 17V17.1",                                    // Warning
    "M12 5V19M5 12H19",                                                        // Plus
    "M10.5 4A6.5 6.5 0 1 1 10.4 4ZM15.5 15.5L21 21",                           // Search
};

/**
 * Change a color of Windows to a pixel, or a pixel to a color of Windows.
 * @param color  The color.
 */
constexpr Pixel swapped(Pixel color) {
    return (color & 0xFF) << 16 | (color & 0xFF00) | (color >> 16 & 0xFF);
}

/**
 * Make a picture with one color.
 * @param size        The size.
 * @param background  The color.
 */
Framebuffer emptyPicture(CSize size, COLORREF background) {
    Framebuffer picture;
    const Size pixels{std::max<int>(size.cx, 1), std::max<int>(size.cy, 1)};
    picture.resize(pixels);
    picture.fill({0, 0, pixels.width, pixels.height}, swapped(background));
    return picture;
}

}  // namespace

void drawPicture(CDC& dc, CPoint position, const Framebuffer& picture) {
    const Size size = picture.size();
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = size.width;
    info.bmiHeader.biHeight = -size.height;  // The first row is at the top.
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(dc, position.x, position.y, static_cast<DWORD>(size.width),
                      static_cast<DWORD>(size.height), 0, 0, 0, static_cast<UINT>(size.height),
                      picture.row(0), &info, DIB_RGB_COLORS);
}

void drawIcon(CDC& dc, const CRect& area, Icon icon, COLORREF color, COLORREF background) {
    dc.FillSolidRect(area, background);
    const int side = std::min(area.Width(), area.Height());
    Framebuffer picture = emptyPicture({side, side}, background);
    const VectorShape shape(kIcons.at(static_cast<std::size_t>(icon)));
    shape.stroke(picture, {side / kIconSide, {}}, kIconLine, swapped(color));
    drawPicture(dc, {area.left + (area.Width() - side) / 2, area.top + (area.Height() - side) / 2}, picture);
}

int logoWidth(int height) { return static_cast<int>(height * kLogoWidth / kLogoHeight + 0.5); }

void drawLogo(CDC& dc, CPoint position, int height, COLORREF background) {
    Framebuffer picture = emptyPicture({logoWidth(height), height}, background);
    const double scale = height / kLogoHeight;
    const auto draw = [&](const char* path, Pixel color, viewer::VectorPoint origin) {
        VectorShape(path).fill(picture, {scale, {origin.x * scale, origin.y * scale}}, color);
    };
    draw(kLogoScreen, kNavy, {});
    draw(kLogoLeftStroke, kWhite, {});
    draw(kLogoRightStroke, kCoral, {});
    draw(kLogoText, kNavy, kLogoTextOrigin);
    drawPicture(dc, position, picture);
}

}  // namespace solidvnc::gui
