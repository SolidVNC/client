// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/scaler.h"

#include <algorithm>
#include <cmath>

namespace solidvnc::viewer {
namespace {

// Two colors can share one 32-bit number, because a sum is 255 * 256 or less.
constexpr std::uint32_t kRedBlue = 0x00FF00FF;
constexpr std::uint32_t kGreen = 0x0000FF00;

}  // namespace

void Scaler::Axis::build(int source, int target) {
    spans.assign(static_cast<std::size_t>(target), {});
    weights.clear();
    const double step = static_cast<double>(source) / target;
    // A smaller copy uses all pixels in the step. A larger copy mixes two pixels.
    const double width = std::max(step, 1.0);
    for (int i = 0; i < target; ++i) {
        const double center = (i + 0.5) * step;
        const double start = std::max(center - width / 2, 0.0);
        const double end = std::min(center + width / 2, static_cast<double>(source));
        Span& span = spans[static_cast<std::size_t>(i)];
        span.first = std::min(static_cast<int>(start), source - 1);
        const int last = std::clamp(static_cast<int>(std::ceil(end)), span.first + 1, source);
        span.count = last - span.first;
        span.weight = weights.size();

        // Round the running total and not each weight. Thus the sum is exactly 256.
        std::uint32_t before = 0;
        for (int pixel = span.first; pixel < last; ++pixel) {
            const double covered = std::min<double>(pixel + 1, end) - start;
            const auto total = pixel + 1 == last
                                   ? 256U
                                   : static_cast<std::uint32_t>(std::lround(256 * covered / (end - start)));
            weights.push_back(total - before);
            before = total;
        }
    }
}

void Scaler::setSizes(Size source, Size target) {
    if (source == source_ && target == result_.size()) return;
    source_ = source;
    horizontal_.build(source.width, target.width);
    vertical_.build(source.height, target.height);
    result_.resize(target);
    const auto width = static_cast<std::size_t>(source.width);
    redBlue_.resize(width);
    green_.resize(width);
    row_.resize(width);
}

void Scaler::draw(const Framebuffer& source, const Rect& area) {
    if (area.empty()) return;
    // Only these original columns have an effect on the area.
    const Span& leftSpan = horizontal_.spans[static_cast<std::size_t>(area.x)];
    const Span& rightSpan = horizontal_.spans[static_cast<std::size_t>(area.x + area.width - 1)];
    const auto left = static_cast<std::size_t>(leftSpan.first);
    const auto right = static_cast<std::size_t>(rightSpan.first + rightSpan.count);

    for (int y = area.y; y < area.y + area.height; ++y) {
        // Join the rows first. This loop is simple, thus the compiler can use
        // vector instructions for it.
        const Span& rows = vertical_.spans[static_cast<std::size_t>(y)];
        std::fill(redBlue_.begin() + static_cast<std::ptrdiff_t>(left),
                  redBlue_.begin() + static_cast<std::ptrdiff_t>(right), 0U);
        std::fill(green_.begin() + static_cast<std::ptrdiff_t>(left),
                  green_.begin() + static_cast<std::ptrdiff_t>(right), 0U);
        for (int i = 0; i < rows.count; ++i) {
            const Pixel* in = source.row(rows.first + i);
            const std::uint32_t weight = vertical_.weights[rows.weight + static_cast<std::size_t>(i)];
            for (std::size_t x = left; x < right; ++x) {
                redBlue_[x] += (in[x] & kRedBlue) * weight;
                green_[x] += ((in[x] & kGreen) >> 8) * weight;
            }
        }
        for (std::size_t x = left; x < right; ++x) {
            row_[x] = ((redBlue_[x] >> 8) & kRedBlue) | (green_[x] & kGreen);
        }

        // Then join the columns.
        Pixel* out = result_.row(y);
        for (int x = area.x; x < area.x + area.width; ++x) {
            const Span& columns = horizontal_.spans[static_cast<std::size_t>(x)];
            const Pixel* in = row_.data() + columns.first;
            const std::uint32_t* weight = horizontal_.weights.data() + columns.weight;
            std::uint32_t redBlue = 0;
            std::uint32_t green = 0;
            for (int i = 0; i < columns.count; ++i) {
                redBlue += (in[i] & kRedBlue) * weight[i];
                green += ((in[i] & kGreen) >> 8) * weight[i];
            }
            out[x] = ((redBlue >> 8) & kRedBlue) | (green & kGreen);
        }
    }
}

}  // namespace solidvnc::viewer
