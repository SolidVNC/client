// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <stdexcept>

#include "viewer/thumbnail.h"

using namespace solidvnc;
using namespace solidvnc::viewer;

namespace {

/**
 * Make a picture with one color.
 * @param size   The size.
 * @param color  The color.
 */
Framebuffer plain(Size size, Pixel color) {
    Framebuffer picture;
    picture.resize(size);
    picture.fill({0, 0, size.width, size.height}, color);
    return picture;
}

}  // namespace

TEST_CASE("A small picture keeps its proportions") {
    const Framebuffer wide = fitPicture(plain({400, 100}, 0x336699), {100, 100});
    CHECK(wide.size() == Size{100, 100});
    CHECK(wide.row(50)[0] == 0x336699);
    CHECK(wide.row(50)[99] == 0x336699);
    CHECK(wide.row(36)[50] == 0);
    CHECK(wide.row(38)[50] == 0x336699);
    const Framebuffer high = fitPicture(plain({1, 1000}, 0x336699), {60, 50});
    CHECK(high.row(25)[0] == 0);
    CHECK(high.row(0)[29] == 0x336699);
    CHECK(fitPicture({}, {4, 4}).size() == Size{4, 4});
}

TEST_CASE("The store keeps one picture for each address") {
    const ThumbnailStore store("./test-thumbnails");
    Framebuffer picture = plain({1920, 1080}, 0x123456);
    picture.fill({0, 0, 1920, 540}, 0xFEDCBA);
    store.save("PC:1", picture);
    const auto loaded = store.load("pc::5901");
    REQUIRE(loaded);
    CHECK(loaded->size() == kThumbnailSize);
    CHECK(loaded->row(0)[0] == 0xFEDCBA);
    CHECK(loaded->row(kThumbnailSize.height - 1)[kThumbnailSize.width - 1] == 0x123456);
    CHECK_FALSE(store.load("pc:2"));
    CHECK_FALSE(store.load("pc:wrong"));
    store.remove("pc:1");
    store.remove("pc:wrong");
    CHECK_FALSE(store.load("pc:1"));
    CHECK_THROWS_AS(ThumbnailStore("no/such/directory").save("pc", picture), std::runtime_error);
}
