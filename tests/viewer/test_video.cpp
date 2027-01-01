// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <thread>

#include "screens.h"
#include "solidvnc/video/video_codec.h"
#include "solidvnc_server.h"
#include "test_viewer.h"

using namespace solidvnc;
using namespace solidvnc::viewer;
using solidvnc::test::SolidVncServer;
using solidvnc::test::TestViewer;

namespace {

constexpr Size kScreen{640, 400};

/** The video functions of this computer. It counts the videos that a server sends. */
class CountingCodec final : public video::VideoCodec {
public:
    /**
     * Use the functions of a codec.
     * @param codec  The codec.
     */
    explicit CountingCodec(const video::VideoCodec& codec) : codec_(codec) {}

    std::unique_ptr<video::VideoEncoder> makeEncoder(const video::VideoFormat& format) const override {
        auto encoder = codec_.makeEncoder(format);
        if (encoder) ++videos;
        return encoder;
    }
    std::unique_ptr<video::VideoDecoder> makeDecoder(Size size) const override { return codec_.makeDecoder(size); }
    bool canDecode() const override { return codec_.canDecode(); }

    mutable std::atomic<int> videos = 0;

private:
    const video::VideoCodec& codec_;
};

/**
 * Wait until a viewer shows the exact pixels of a picture.
 * @param viewer   The viewer.
 * @param picture  The picture.
 * @return False if this did not occur in 20 seconds.
 */
bool waitForPicture(TestViewer& viewer, const Framebuffer& picture) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (std::chrono::steady_clock::now() < end) {
        if (viewer.connection.picture().read([&](const Framebuffer& shown) { return test::samePicture(shown, picture); })) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return false;
}

}  // namespace

// Set SOLIDVNC_NEEDS_VIDEO on a computer that must have the functions.
TEST_CASE("Moving pictures come as video, and the user can switch it off") {
    const video::VideoCodec* const system = video::systemCodec();
    if (system == nullptr || !system->canDecode() || !system->makeEncoder({{320, 200}, 30, 200'000})) {
        MESSAGE("This computer has no H.264 functions, thus there is no video to test.");
        const char* const needed = std::getenv("SOLIDVNC_NEEDS_VIDEO");
        CHECK((needed == nullptr || *needed == '\0'));
        return;
    }
    for (const bool permitted : {true, false}) {
        CAPTURE(permitted);
        const CountingCodec codec(*system);
        test::SignInRules rules;
        rules.video = &codec;
        SolidVncServer server(kScreen, Feature::None, ".", rules);
        ViewerOptions options;
        options.video = permitted;
        TestViewer viewer(server.address(), options);
        viewer.accept();
        viewer.next<event::Connected>();
        const Framebuffer picture = test::photoScreen(kScreen);
        server.playVideo(picture, 60);
        CHECK((codec.videos > 0) == permitted);
        CHECK(waitForPicture(viewer, picture));
    }
}
