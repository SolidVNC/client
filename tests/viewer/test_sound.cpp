// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <chrono>
#include <thread>
#include <vector>

#include "viewer/sound_output.h"

using namespace solidvnc;
using namespace solidvnc::viewer;

namespace {

/** A sound device that keeps the samples, and plays them only in playAll(). */
class TestOutput final : public SoundOutput {
public:
    /** Play all of the samples. */
    void playAll() { waiting_ = 0; }

    std::vector<SoundFormat> formats;   ///< The formats of all calls of open().
    std::vector<std::int16_t> samples;  ///< All of the samples.
    bool works = true;                  ///< False to refuse each format.
    bool isOpen = false;

protected:
    bool open(const SoundFormat& format) override {
        CHECK_FALSE(isOpen);
        formats.push_back(format);
        isOpen = works;
        return works;
    }
    void close() noexcept override {
        isOpen = false;
        waiting_ = 0;
    }
    std::size_t waiting() override { return waiting_; }
    void write(std::span<const std::int16_t> data) override {
        CHECK(isOpen);
        samples.insert(samples.end(), data.begin(), data.end());
        waiting_ += data.size() / static_cast<std::size_t>(formats.back().channels);
    }

private:
    std::size_t waiting_ = 0;
};

constexpr SoundFormat kFormat{1000, 2};
constexpr std::size_t kLead = SoundOutput::kLeadMilliseconds * 2;  ///< In samples of kFormat.

}  // namespace

TEST_CASE("The sound starts after a short silence") {
    TestOutput output;
    const std::vector<std::int16_t> block{1, 2, 3, 4};
    output.play(kFormat, block);
    output.play(kFormat, block);
    std::vector<std::int16_t> expected(kLead);
    for (int i = 0; i < 2; ++i) expected.insert(expected.end(), block.begin(), block.end());
    CHECK(output.samples == expected);

    // After an interruption, there is a silence again.
    output.playAll();
    output.play(kFormat, block);
    CHECK(output.samples.size() == expected.size() + kLead + block.size());
    CHECK(output.formats.size() == 1);
}

TEST_CASE("The sound does not stay behind the picture") {
    TestOutput output;
    const std::vector<std::int16_t> block(100 * 2, 7);  // 100 ms
    for (int i = 0; i < 50; ++i) output.play(kFormat, block);
    const std::size_t largest = (SoundOutput::kMaxMilliseconds + 100) * 2;
    CHECK(output.samples.size() <= largest);
    CHECK(output.samples.size() >= SoundOutput::kMaxMilliseconds * 2);
    output.playAll();
    output.play(kFormat, block);
    CHECK(output.samples.size() > largest);
}

TEST_CASE("A new sound format opens the device again") {
    TestOutput output;
    const std::vector<std::int16_t> block{1, 2};
    output.play(kFormat, block);
    output.play({2000, 1}, block);
    CHECK(output.formats == std::vector<SoundFormat>{kFormat, {2000, 1}});

    // The program tries a format that does not operate only one time.
    output.works = false;
    const std::size_t count = output.samples.size();
    for (int i = 0; i < 3; ++i) output.play({3000, 1}, block);
    CHECK(output.formats.size() == 3);
    CHECK(output.samples.size() == count);
    CHECK_FALSE(output.test());
    output.works = true;
    CHECK(output.test());
    CHECK_FALSE(output.isOpen);
}

TEST_CASE("The sound device of this computer plays at the correct speed") {
    const auto output = makeSoundOutput();
    if (!output) return;  // CI computers usually have no device.
    const std::vector<std::int16_t> block(441 * 2);  // 10 ms
    for (int i = 0; i < 30; ++i) {
        output->play({44100, 2}, block);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    output->play({22050, 1}, block);
}
