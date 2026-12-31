// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <stdexcept>

#include "viewer/vector_shape.h"

using namespace solidvnc;
using namespace solidvnc::viewer;

namespace {

/**
 * Get the brightness of all pixels together, in units of one white pixel.
 * @param picture  A gray picture.
 */
double brightness(const Framebuffer& picture) {
    double sum = 0;
    for (int y = 0; y < picture.size().height; ++y) {
        for (int x = 0; x < picture.size().width; ++x) sum += (picture.row(y)[x] & 0xFF) / 255.0;
    }
    return sum;
}

/** Make a black picture. */
Framebuffer blackPicture(int side) {
    Framebuffer picture;
    picture.resize({side, side});
    return picture;
}

}  // namespace

TEST_CASE("VectorShape fills an exact square, and keeps a hole") {
    Framebuffer picture = blackPicture(10);
    VectorShape("M1 1H9V9H1ZM3 3V7H7V3Z").fill(picture, {}, 0xFFFFFF);
    CHECK(picture.row(0)[0] == 0);
    CHECK(picture.row(1)[1] == 0xFFFFFF);
    CHECK(picture.row(5)[5] == 0);
    CHECK(brightness(picture) == doctest::Approx(64 - 16));
}

TEST_CASE("VectorShape has smooth edges and correct curves") {
    // Two half circles with the radius 8 have an area of 201.
    Framebuffer picture = blackPicture(20);
    VectorShape("M10 2A8 8 0 0 1 10 18A8 8 0 0 1 10 2Z").fill(picture, {}, 0xFFFFFF);
    CHECK(brightness(picture) == doctest::Approx(201).epsilon(0.01));
    // A half pixel gives a half color.
    Framebuffer half = blackPicture(2);
    VectorShape("M0 0H0.5V2H0Z").fill(half, {}, 0xFFFFFF);
    CHECK((half.row(0)[0] & 0xFF) == doctest::Approx(128).epsilon(0.02));
}

TEST_CASE("VectorShape draws lines with the correct width") {
    Framebuffer picture = blackPicture(20);
    VectorShape("M4 10H16").stroke(picture, {}, 2, 0xFFFFFF);
    CHECK(picture.row(10)[10] == 0xFFFFFF);
    CHECK(picture.row(13)[10] == 0);
    CHECK(brightness(picture) == doctest::Approx(24 + 3.1).epsilon(0.05));  // The ends are round.
}

TEST_CASE("VectorShape does not draw outside of the picture") {
    Framebuffer picture = blackPicture(4);
    const VectorShape shape("M-50 -50L50 -50L50 50L-50 50Z");
    shape.fill(picture, {2, {1, 1}}, 0x123456);
    shape.stroke(picture, {2, {1, 1}}, 3, 0xFFFFFF);
    CHECK(picture.row(3)[3] == 0x123456);
}

TEST_CASE("VectorShape refuses incorrect data") {
    CHECK_THROWS_AS(VectorShape("L1 1"), std::invalid_argument);
    CHECK_THROWS_AS(VectorShape("M1 1X2 2"), std::invalid_argument);
    CHECK_THROWS_AS(VectorShape("M1"), std::invalid_argument);
}
