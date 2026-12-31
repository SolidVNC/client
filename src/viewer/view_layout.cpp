// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/view_layout.h"

#include <algorithm>
#include <cstdint>

namespace solidvnc::viewer {
namespace {

/**
 * Calculate value * numerator / denominator with 64 bits.
 * @param value        The value.
 * @param numerator    The new scale.
 * @param denominator  The old scale. It must not be 0.
 */
int scale(int value, int numerator, int denominator) {
    return static_cast<int>(static_cast<std::int64_t>(value) * numerator / denominator);
}

/**
 * Change one side of a remote area to window pixels.
 * @param start    The start of the area.
 * @param length   The length of the area.
 * @param picture  The length of the picture in the window.
 * @param remote   The length of the remote picture.
 * @param offset   The start of the picture in the window.
 * @param outStart   Receives the start.
 * @param outLength  Receives the length.
 */
void sideToWindow(int start, int length, int picture, int remote, int offset, int& outStart,
                  int& outLength) {
    int first = start;
    int last = start + length;
    if (picture != remote) {
        // The scaler mixes the pixels that are adjacent, thus include one more on each side.
        first = std::max(0, scale(std::max(0, start - 1), picture, remote) - 1);
        last = std::min(picture, scale(last + 1, picture, remote) + 2);
    }
    outStart = offset + first;
    outLength = last - first;
}

}  // namespace

void ViewLayout::update(Size remote, Size window, ScaleMode mode) {
    remote_ = remote;
    window_ = window;
    Size size = remote;
    if (mode == ScaleMode::Fit && remote.area() > 0 && window.width > 0 && window.height > 0) {
        // Use the full width, unless the height is then too large.
        size = {window.width, std::max(1, scale(remote.height, window.width, remote.width))};
        if (size.height > window.height) {
            size = {std::max(1, scale(remote.width, window.height, remote.height)), window.height};
        }
    }
    picture_.width = size.width;
    picture_.height = size.height;
    scrollTo(scroll_);
}

Point ViewLayout::maxScroll() const noexcept {
    return {std::max(0, picture_.width - window_.width),
            std::max(0, picture_.height - window_.height)};
}

void ViewLayout::scrollTo(Point position) {
    const Point limit = maxScroll();
    scroll_ = {std::clamp(position.x, 0, limit.x), std::clamp(position.y, 0, limit.y)};
    place();
}

void ViewLayout::place() {
    picture_.x = std::max(0, (window_.width - picture_.width) / 2) - scroll_.x;
    picture_.y = std::max(0, (window_.height - picture_.height) / 2) - scroll_.y;
}

Point ViewLayout::toRemote(Point position) const noexcept {
    if (picture_.empty() || remote_.area() == 0) return {};
    const int x = scale(position.x - picture_.x, remote_.width, picture_.width);
    const int y = scale(position.y - picture_.y, remote_.height, picture_.height);
    return {std::clamp(x, 0, remote_.width - 1), std::clamp(y, 0, remote_.height - 1)};
}

Rect ViewLayout::toWindow(const Rect& area) const noexcept {
    Rect result;
    if (area.empty() || remote_.area() == 0) return result;
    sideToWindow(area.x, area.width, picture_.width, remote_.width, picture_.x, result.x,
                 result.width);
    sideToWindow(area.y, area.height, picture_.height, remote_.height, picture_.y, result.y,
                 result.height);
    return result;
}

Size sizeInsideBars(Size picture, Size window, Size bars) noexcept {
    Size space = window;
    // One bar takes space, and the other bar can then become necessary.
    for (int pass = 0; pass < 2; ++pass) {
        const bool horizontal = picture.width > space.width;
        const bool vertical = picture.height > space.height;
        space = {std::max(0, window.width - (vertical ? bars.width : 0)),
                 std::max(0, window.height - (horizontal ? bars.height : 0))};
    }
    return space;
}

Rect intersect(const Rect& a, const Rect& b) noexcept {
    const int left = std::max(a.x, b.x);
    const int top = std::max(a.y, b.y);
    return {left, top, std::max(0, std::min(a.x + a.width, b.x + b.width) - left),
            std::max(0, std::min(a.y + a.height, b.y + b.height) - top)};
}

}  // namespace solidvnc::viewer
