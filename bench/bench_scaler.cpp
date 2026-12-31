// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// Compares the scaler with other methods, with synthetic screens.
// Refer to docs/benchmarks.md.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <vector>

#include "screens.h"
#include "viewer/scaler.h"

using namespace solidvnc;
using solidvnc::viewer::Scaler;

namespace {

/** Draws a full copy of the first picture in the second picture. */
using Method = std::function<void(const Framebuffer&, Framebuffer&)>;

/**
 * Use the one nearest pixel.
 * @param source  The original.
 * @param target  The copy. It has its size.
 */
void nearest(const Framebuffer& source, Framebuffer& target) {
    const Size from = source.size();
    const Size to = target.size();
    std::vector<int> columns;
    for (int x = 0; x < to.width; ++x) columns.push_back((2 * x + 1) * from.width / (2 * to.width));
    for (int y = 0; y < to.height; ++y) {
        const Pixel* in = source.row((2 * y + 1) * from.height / (2 * to.height));
        Pixel* out = target.row(y);
        for (int x = 0; x < to.width; ++x) out[x] = in[columns[static_cast<std::size_t>(x)]];
    }
}

/**
 * Mix the four nearest pixels.
 * @param source  The original.
 * @param target  The copy. It has its size.
 */
void bilinear(const Framebuffer& source, Framebuffer& target) {
    /** Two adjacent pixels on one axis, and the weight of the second one. */
    struct Pair {
        int first;
        int second;
        std::uint32_t weight;
    };
    const auto pairs = [](int from, int to) {
        std::vector<Pair> result;
        for (int i = 0; i < to; ++i) {
            const double position = std::clamp((i + 0.5) * from / to - 0.5, 0.0, from - 1.0);
            const int first = static_cast<int>(position);
            result.push_back({first, std::min(first + 1, from - 1),
                              static_cast<std::uint32_t>(std::lround((position - first) * 256))});
        }
        return result;
    };
    // Mix two pixels. Red and blue share one number.
    const auto mix = [](Pixel a, Pixel b, std::uint32_t weight) {
        const std::uint32_t redBlue = ((a & 0xFF00FF) * (256 - weight) + (b & 0xFF00FF) * weight) >> 8;
        const std::uint32_t green = ((a & 0xFF00) * (256 - weight) + (b & 0xFF00) * weight) >> 8;
        return (redBlue & 0xFF00FF) | (green & 0xFF00);
    };
    const auto columns = pairs(source.size().width, target.size().width);
    const auto rows = pairs(source.size().height, target.size().height);
    for (int y = 0; y < target.size().height; ++y) {
        const Pair& row = rows[static_cast<std::size_t>(y)];
        const Pixel* top = source.row(row.first);
        const Pixel* bottom = source.row(row.second);
        Pixel* out = target.row(y);
        for (const Pair& column : columns) {
            *out++ = mix(mix(top[column.first], top[column.second], column.weight),
                         mix(bottom[column.first], bottom[column.second], column.weight), row.weight);
        }
    }
}

/**
 * Calculate the exact average with floating-point numbers. This method is
 * the reference for the quality.
 * @param source  The original.
 * @param target  The copy. It has its size.
 */
void exactAverage(const Framebuffer& source, Framebuffer& target) {
    const double stepX = static_cast<double>(source.size().width) / target.size().width;
    const double stepY = static_cast<double>(source.size().height) / target.size().height;
    for (int y = 0; y < target.size().height; ++y) {
        const double top = y * stepY;
        for (int x = 0; x < target.size().width; ++x) {
            const double left = x * stepX;
            double sums[3] = {};
            for (int row = static_cast<int>(top); row < std::min<double>(top + stepY, source.size().height); ++row) {
                const double high = std::min(row + 1.0, top + stepY) - std::max<double>(row, top);
                for (int column = static_cast<int>(left);
                     column < std::min<double>(left + stepX, source.size().width); ++column) {
                    const double wide = std::min(column + 1.0, left + stepX) - std::max<double>(column, left);
                    for (int color = 0; color < 3; ++color) {
                        sums[color] += high * wide * (source.row(row)[column] >> (8 * color) & 0xFF);
                    }
                }
            }
            Pixel pixel = 0;
            for (int color = 0; color < 3; ++color) {
                pixel |= static_cast<Pixel>(std::lround(sums[color] / (stepX * stepY))) << (8 * color);
            }
            target.row(y)[x] = pixel;
        }
    }
}

/**
 * Get the usual difference of a color between two pictures (root mean square).
 * @param a  The first picture.
 * @param b  The second picture. It has the same size.
 */
double difference(const Framebuffer& a, const Framebuffer& b) {
    double sum = 0;
    for (int y = 0; y < a.size().height; ++y) {
        for (int x = 0; x < a.size().width; ++x) {
            for (int shift = 0; shift < 24; shift += 8) {
                const int delta = static_cast<int>(a.row(y)[x] >> shift & 0xFF) -
                                  static_cast<int>(b.row(y)[x] >> shift & 0xFF);
                sum += delta * delta;
            }
        }
    }
    return std::sqrt(sum / (3.0 * static_cast<double>(a.size().area())));
}

/**
 * Get the median time of a function in milliseconds.
 * @param rounds  The number of measurements.
 * @param action  The function.
 */
double measure(int rounds, const std::function<void()>& action) {
    std::vector<double> times;
    for (int i = 0; i < rounds; ++i) {
        const auto start = std::chrono::steady_clock::now();
        action();
        times.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    std::nth_element(times.begin(), times.begin() + rounds / 2, times.end());
    return times[static_cast<std::size_t>(rounds) / 2];
}

}  // namespace

/**
 * Start the program.
 * @param count   The number of arguments.
 * @param values  The arguments: the number of measurements (optional).
 */
int main(int count, char** values) {
    const int rounds = count > 1 ? std::max(1, std::atoi(values[1])) : 25;
    constexpr struct {
        Size source;
        Size target;
    } kLoads[] = {{{1920, 1080}, {1280, 720}},
                  {{2560, 1440}, {1920, 1080}},
                  {{3840, 2160}, {1280, 720}},
                  {{1280, 720}, {1920, 1080}}};
    std::printf("%-24s %-12s %10s %12s\n", "sizes", "method", "ms", "difference");
    for (const auto& load : kLoads) {
        const Framebuffer source = test::textScreen(load.source);
        const Rect full{0, 0, load.target.width, load.target.height};
        Framebuffer reference;
        Framebuffer target;
        reference.resize(load.target);
        target.resize(load.target);
        exactAverage(source, reference);
        char name[40];
        std::snprintf(name, sizeof name, "%dx%d to %dx%d", load.source.width, load.source.height,
                      load.target.width, load.target.height);
        // The reference has a meaning only for a smaller copy.
        const bool smaller = load.target.width < load.source.width;
        const auto report = [&](const char* method, double time, const Framebuffer& result) {
            std::printf("%-24s %-12s %10.2f ", name, method, time);
            if (smaller) std::printf("%12.1f\n", difference(result, reference));
            else std::printf("%12s\n", "-");
        };
        const auto other = [&](const char* method, const Method& draw) {
            const double time = measure(rounds, [&] { draw(source, target); });
            report(method, time, target);
        };
        other("nearest", nearest);
        other("bilinear", bilinear);
        Scaler scaler;
        scaler.setSizes(load.source, load.target);
        const double time = measure(rounds, [&] { scaler.draw(source, full); });
        report("Scaler", time, scaler.result());
        // One typed word changes only a small area.
        const double word = measure(rounds * 20, [&] { scaler.draw(source, {200, 100, 60, 18}); });
        std::printf("%-24s %-12s %10.3f %12s\n", name, "one word", word, "");
    }
}
