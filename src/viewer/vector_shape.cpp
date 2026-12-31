// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/vector_shape.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

namespace solidvnc::viewer {
namespace {

constexpr double kPi = 3.14159265358979323846;

/** The number of straight lines that replace one curve. */
constexpr int kCurveSteps = 12;

/** Reads the commands and the numbers of SVG path data. */
class PathReader {
public:
    explicit PathReader(std::string_view text) : text_(text) {}

    /** Tell if there is no more data. */
    bool atEnd() {
        skipSpace();
        return next_ == text_.size();
    }

    /**
     * Read a command letter, if the next character is one.
     * @param last  The last command. It continues if there is no new letter.
     */
    char command(char last) {
        skipSpace();
        const char next = text_[next_];
        if (next < 'A' || next > 'Z') return last;
        ++next_;
        return next;
    }

    /** Read one number. */
    double number() {
        skipSpace();
        const std::size_t start = next_;
        if (next_ < text_.size() && text_[next_] == '-') ++next_;
        while (next_ < text_.size() && (isDigit(text_[next_]) || text_[next_] == '.')) ++next_;
        if (next_ == start) throw std::invalid_argument("A number is missing in a shape.");
        return parse(text_.substr(start, next_ - start));
    }

    /** Read two numbers. */
    VectorPoint point() {
        const double x = number();
        return {x, number()};
    }

private:
    static bool isDigit(char value) { return value >= '0' && value <= '9'; }

    /**
     * Change text to a number. The functions of the C library use the
     * decimal character of the user's language, thus they are not correct here.
     * @param text  A number without an exponent.
     */
    static double parse(std::string_view text) {
        const bool negative = text.front() == '-';
        if (negative) text.remove_prefix(1);
        double value = 0;
        double unit = 0;  // It is zero before the decimal character.
        for (const char digit : text) {
            if (digit == '.') {
                unit = 0.1;
            } else if (unit == 0) {
                value = value * 10 + (digit - '0');
            } else {
                value += unit * (digit - '0');
                unit /= 10;
            }
        }
        return negative ? -value : value;
    }

    void skipSpace() {
        while (next_ < text_.size() && (text_[next_] == ' ' || text_[next_] == ',')) ++next_;
    }

    std::string_view text_;
    std::size_t next_ = 0;
};

/**
 * Add the points of a part of a circle.
 * @param line    Receives the points. Its last point is the start.
 * @param radius  The radius.
 * @param large   Use the longer one of the two possible arcs.
 * @param sweep   Go clockwise.
 * @param end     The end.
 */
void addArc(std::vector<VectorPoint>& line, double radius, bool large, bool sweep, VectorPoint end) {
    const VectorPoint start = line.back();
    const VectorPoint half{(end.x - start.x) / 2, (end.y - start.y) / 2};
    const double distance = std::hypot(half.x, half.y);
    if (distance == 0) return;
    radius = std::max(radius, distance);
    // The center is on the line through the middle, at a right angle to it.
    const double offset = std::sqrt(radius * radius - distance * distance) / distance *
                          (large == sweep ? -1 : 1);
    const VectorPoint center{start.x + half.x - half.y * offset, start.y + half.y + half.x * offset};
    const double first = std::atan2(start.y - center.y, start.x - center.x);
    double angle = std::atan2(end.y - center.y, end.x - center.x) - first;
    if (sweep && angle < 0) angle += 2 * kPi;
    if (!sweep && angle > 0) angle -= 2 * kPi;
    const int steps = std::max(2, static_cast<int>(std::ceil(std::abs(angle) / kPi * 2 * kCurveSteps)));
    for (int i = 1; i < steps; ++i) {
        const double at = first + angle * i / steps;
        line.push_back({center.x + radius * std::cos(at), center.y + radius * std::sin(at)});
    }
    line.push_back(end);
}

/**
 * Add the points of a Bezier curve.
 * @param line  Receives the points. Its last point is the start.
 * @param a     The first control point.
 * @param b     The second control point.
 * @param end   The end.
 */
void addCurve(std::vector<VectorPoint>& line, VectorPoint a, VectorPoint b, VectorPoint end) {
    const VectorPoint start = line.back();
    for (int i = 1; i <= kCurveSteps; ++i) {
        const double t = static_cast<double>(i) / kCurveSteps;
        const double u = 1 - t;
        const auto mix = [&](double p0, double p1, double p2, double p3) {
            return u * u * u * p0 + 3 * u * u * t * p1 + 3 * u * t * t * p2 + t * t * t * p3;
        };
        line.push_back({mix(start.x, a.x, b.x, end.x), mix(start.y, a.y, b.y, end.y)});
    }
}

/**
 * Get the position of a point in the picture.
 * @param point  The point of the shape.
 * @param place  The size and the position of the shape.
 */
VectorPoint placed(VectorPoint point, const ShapePlacement& place) {
    return {point.x * place.scale + place.origin.x, point.y * place.scale + place.origin.y};
}

/**
 * Mix a color with a pixel.
 * @param pixel  The pixel.
 * @param color  The color.
 * @param share  The part of the pixel that the color covers, from 0 to 1.
 */
void mix(Pixel& pixel, Pixel color, double share) {
    const auto weight = static_cast<Pixel>(std::clamp(share, 0.0, 1.0) * 256 + 0.5);
    const auto part = [&](Pixel mask) {
        return ((pixel & mask) * (256 - weight) + (color & mask) * weight) >> 8 & mask;
    };
    pixel = part(0xFF00FF) | part(0x00FF00);
}

}  // namespace

VectorShape::VectorShape(std::string_view path) {
    PathReader reader(path);
    char command = 'M';
    while (!reader.atEnd()) {
        command = reader.command(command);
        if (command == 'M') {
            lines_.push_back({reader.point()});
            command = 'L';  // More points after a start are lines.
            continue;
        }
        if (lines_.empty()) throw std::invalid_argument("A shape has no start.");
        // A line after the end of an outline starts at the same point.
        Line& line = lines_.back();
        const VectorPoint last = line.back();
        switch (command) {
            case 'L': line.push_back(reader.point()); break;
            case 'H': line.push_back({reader.number(), last.y}); break;
            case 'V': line.push_back({last.x, reader.number()}); break;
            case 'C': {
                const VectorPoint a = reader.point();
                const VectorPoint b = reader.point();
                addCurve(line, a, b, reader.point());
                break;
            }
            case 'Q': {
                // Each quadratic curve is also a cubic curve.
                const VectorPoint a = reader.point();
                const VectorPoint end = reader.point();
                addCurve(line, {last.x + (a.x - last.x) * 2 / 3, last.y + (a.y - last.y) * 2 / 3},
                         {end.x + (a.x - end.x) * 2 / 3, end.y + (a.y - end.y) * 2 / 3}, end);
                break;
            }
            case 'A': {
                const double radius = reader.number();
                reader.number();  // The second radius is the same,
                reader.number();  // and the rotation has no effect on a circle.
                const bool large = reader.number() != 0;
                const bool sweep = reader.number() != 0;
                addArc(line, radius, large, sweep, reader.point());
                break;
            }
            case 'Z': line.push_back(line.front()); break;
            default: throw std::invalid_argument("A shape has an unknown command.");
        }
    }
}

void VectorShape::fill(Framebuffer& target, const ShapePlacement& place, Pixel color) const {
    // Divide each row into thin bands. In each band, find where the outline
    // crosses the middle, and add the exact length between the crossings.
    constexpr int kBands = 8;
    struct Crossing {
        double x;
        int direction;
    };
    const Size size = target.size();
    std::vector<Crossing> crossings;
    std::vector<double> cover(static_cast<std::size_t>(size.width));
    for (int y = 0; y < size.height; ++y) {
        std::fill(cover.begin(), cover.end(), 0.0);
        for (int band = 0; band < kBands; ++band) {
            const double middle = y + (band + 0.5) / kBands;
            crossings.clear();
            for (const Line& line : lines_) {
                for (std::size_t i = 0; i < line.size(); ++i) {
                    const VectorPoint a = placed(line[i], place);
                    const VectorPoint b = placed(line[(i + 1) % line.size()], place);
                    if ((a.y <= middle) == (b.y <= middle)) continue;
                    crossings.push_back({a.x + (b.x - a.x) * (middle - a.y) / (b.y - a.y), a.y < b.y ? 1 : -1});
                }
            }
            std::sort(crossings.begin(), crossings.end(),
                      [](const Crossing& a, const Crossing& b) { return a.x < b.x; });
            int winding = 0;
            for (std::size_t i = 0; i + 1 < crossings.size(); ++i) {
                winding += crossings[i].direction;
                if (winding == 0) continue;
                const double left = std::max(crossings[i].x, 0.0);
                const double right = std::min<double>(crossings[i + 1].x, size.width);
                for (int x = static_cast<int>(left); x < right; ++x) {
                    cover[static_cast<std::size_t>(x)] +=
                        (std::min<double>(right, x + 1) - std::max<double>(left, x)) / kBands;
                }
            }
        }
        Pixel* row = target.row(y);
        for (int x = 0; x < size.width; ++x) mix(row[x], color, cover[static_cast<std::size_t>(x)]);
    }
}

void VectorShape::stroke(Framebuffer& target, const ShapePlacement& place, double width, Pixel color) const {
    const double radius = std::max(width * place.scale, 1.0) / 2;
    const Size size = target.size();
    // Keep the shortest distance from each pixel to a line.
    std::vector<double> nearest(static_cast<std::size_t>(size.width) * static_cast<std::size_t>(size.height),
                                radius + 1);
    const auto limit = [](double value, int maximum) {
        return static_cast<int>(std::clamp<double>(value, 0, maximum));
    };
    for (const Line& line : lines_) {
        for (std::size_t i = 0; i + 1 < line.size() || (i == 0 && line.size() == 1); ++i) {
            const VectorPoint a = placed(line[i], place);
            const VectorPoint b = placed(line[std::min(i + 1, line.size() - 1)], place);
            const double dx = b.x - a.x;
            const double dy = b.y - a.y;
            const double length = dx * dx + dy * dy;
            const int bottom = limit(std::max(a.y, b.y) + radius + 1, size.height);
            const int right = limit(std::max(a.x, b.x) + radius + 1, size.width);
            for (int y = limit(std::min(a.y, b.y) - radius - 1, size.height); y < bottom; ++y) {
                for (int x = limit(std::min(a.x, b.x) - radius - 1, size.width); x < right; ++x) {
                    const double px = x + 0.5 - a.x;
                    const double py = y + 0.5 - a.y;
                    const double at = length == 0 ? 0 : std::clamp((px * dx + py * dy) / length, 0.0, 1.0);
                    double& value = nearest[static_cast<std::size_t>(y) * static_cast<std::size_t>(size.width) +
                                            static_cast<std::size_t>(x)];
                    value = std::min(value, std::hypot(px - at * dx, py - at * dy));
                }
            }
        }
    }
    const double* value = nearest.data();
    for (int y = 0; y < size.height; ++y) {
        Pixel* row = target.row(y);
        for (int x = 0; x < size.width; ++x) mix(row[x], color, radius + 0.5 - *value++);
    }
}

}  // namespace solidvnc::viewer
