// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdlib>

#include "screens.h"
#include "viewer/scaler.h"
#include "viewer/view_layout.h"

using namespace solidvnc;
using namespace solidvnc::viewer;

namespace {

/**
 * Tell if a rectangle has a point.
 * @param area  The rectangle.
 * @param x     The column.
 * @param y     The row.
 */
bool contains(const Rect& area, int x, int y) {
    return x >= area.x && y >= area.y && x < area.x + area.width && y < area.y + area.height;
}

}  // namespace

TEST_CASE("Fit keeps the shape of the picture and puts it in the middle") {
    ViewLayout layout;
    layout.update({1600, 1200}, {1000, 600}, ScaleMode::Fit);
    CHECK(layout.picture() == Rect{100, 0, 800, 600});
    CHECK(layout.scaled());
    layout.update({1920, 1080}, {960, 800}, ScaleMode::Fit);
    CHECK(layout.picture() == Rect{0, 130, 960, 540});
    CHECK(layout.toRemote({480, 400}) == Point{960, 540});
    CHECK(layout.toRemote({-5, 5000}) == Point{0, 1079});
}

TEST_CASE("Actual size scrolls") {
    ViewLayout layout;
    layout.update({1000, 500}, {600, 600}, ScaleMode::Actual);
    CHECK(layout.maxScroll() == Point{400, 0});
    layout.scrollTo({9999, 9999});
    CHECK(layout.scroll() == Point{400, 0});
    CHECK(layout.picture() == Rect{-400, 50, 1000, 500});
    CHECK(layout.toRemote({0, 50}) == Point{400, 0});
    // A larger window needs less scrolling.
    layout.update({1000, 500}, {900, 600}, ScaleMode::Actual);
    CHECK(layout.scroll() == Point{100, 0});
}

TEST_CASE("An empty window or an empty picture is not an error") {
    ViewLayout layout;
    layout.update({}, {100, 100}, ScaleMode::Fit);
    CHECK(layout.toRemote({5, 5}) == Point{});
    layout.update({100, 100}, {}, ScaleMode::Fit);
    CHECK(layout.toWindow({}).empty());
}

TEST_CASE("Scroll bars are there only when they are necessary") {
    constexpr Size kBars{16, 18};
    CHECK(sizeInsideBars({1024, 768}, {1024, 768}, kBars) == Size{1024, 768});
    CHECK(sizeInsideBars({1025, 100}, {1024, 768}, kBars) == Size{1024, 750});
    // The horizontal bar makes the vertical bar necessary.
    CHECK(sizeInsideBars({1025, 768}, {1024, 768}, kBars) == Size{1008, 750});
    CHECK(sizeInsideBars({500, 500}, {10, 10}, kBars) == Size{0, 0});
}

TEST_CASE("The scaler keeps a picture that has one color") {
    Framebuffer source;
    source.resize({97, 61});
    source.fill({0, 0, 97, 61}, 0x12FE80);
    for (const Size target : {Size{40, 23}, Size{97, 61}, Size{200, 130}, Size{1, 1}}) {
        Scaler scaler;
        scaler.setSizes(source.size(), target);
        scaler.draw(source, {0, 0, target.width, target.height});
        bool same = true;
        for (int y = 0; y < target.height; ++y) {
            const Pixel* row = scaler.result().row(y);
            same = same && std::all_of(row, row + target.width, [](Pixel p) { return p == 0x12FE80; });
        }
        CHECK(same);
    }
}

TEST_CASE("Half the size is the average of four pixels") {
    Framebuffer source;
    source.resize({2, 2});
    source.row(0)[0] = 0xFF0000;
    source.row(0)[1] = 0x00FF00;
    source.row(1)[0] = 0x0000FF;
    source.row(1)[1] = 0x000000;
    Scaler scaler;
    scaler.setSizes({2, 2}, {1, 1});
    scaler.draw(source, {0, 0, 1, 1});
    const Pixel pixel = scaler.result().row(0)[0];
    for (const int shift : {0, 8, 16}) CHECK(std::abs(static_cast<int>(pixel >> shift & 0xFF) - 63) <= 1);
}

TEST_CASE("A part that the scaler draws again is the same as a full picture") {
    test::Random random(7);
    const Size remote{640, 400};
    for (const Size window : {Size{333, 222}, Size{1000, 700}}) {
        ViewLayout layout;
        layout.update(remote, window, ScaleMode::Fit);
        const Size target{layout.picture().width, layout.picture().height};
        Framebuffer picture = test::textScreen(remote);
        Scaler parts;
        parts.setSizes(remote, target);
        parts.draw(picture, {0, 0, target.width, target.height});
        for (int i = 0; i < 50; ++i) {
            const Rect change{random.below(600), random.below(380), 1 + random.below(40), 1 + random.below(20)};
            picture.fill(change, random.next() & 0xFFFFFF);
            Rect area = layout.toWindow(change);
            area.x -= layout.picture().x;
            area.y -= layout.picture().y;
            parts.draw(picture, area);
        }
        Scaler full;
        full.setSizes(remote, target);
        full.draw(picture, {0, 0, target.width, target.height});
        CHECK(test::samePicture(parts.result(), full.result()));
    }
}

TEST_CASE("The window area of a change contains all of its pixels") {
    ViewLayout layout;
    layout.update({800, 600}, {500, 500}, ScaleMode::Fit);
    const Rect change{100, 200, 30, 40};
    const Rect area = layout.toWindow(change);
    for (int y = 0; y < 500; ++y) {
        for (int x = 0; x < 500; ++x) {
            const Point remote = layout.toRemote({x, y});
            if (contains(layout.picture(), x, y) && contains(change, remote.x, remote.y)) {
                REQUIRE(contains(area, x, y));
            }
        }
    }
}
