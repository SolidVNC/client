// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
// The sound device of Android 8 and later.
#include <aaudio/AAudio.h>

#include <algorithm>

#include "viewer/sound_output.h"

namespace solidvnc::viewer {
namespace {

/** Plays sound with AAudio. */
class AndroidOutput final : public SoundOutput {
public:
    ~AndroidOutput() override { close(); }

protected:
    bool open(const SoundFormat& format) override {
        format_ = format;
        channels_ = static_cast<std::size_t>(format.channels);
        AAudioStreamBuilder* builder = nullptr;
        if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) return false;
        AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
        AAudioStreamBuilder_setChannelCount(builder, format.channels);
        AAudioStreamBuilder_setSampleRate(builder, format.rate);
        AAudioStreamBuilder_setBufferCapacityInFrames(builder, 2 * kMaxMilliseconds * format.rate / 1000);
        const aaudio_result_t result = AAudioStreamBuilder_openStream(builder, &stream_);
        AAudioStreamBuilder_delete(builder);
        if (result != AAUDIO_OK) {
            stream_ = nullptr;
            return false;
        }
        AAudioStream_setBufferSizeInFrames(stream_, AAudioStream_getBufferCapacityInFrames(stream_));
        if (AAudioStream_requestStart(stream_) == AAUDIO_OK) return true;
        close();
        return false;
    }

    void close() noexcept override {
        if (stream_ != nullptr) AAudioStream_close(stream_);
        stream_ = nullptr;
    }

    std::size_t waiting() override {
        if (stream_ == nullptr) return 0;
        const auto count = AAudioStream_getFramesWritten(stream_) - AAudioStream_getFramesRead(stream_);
        return static_cast<std::size_t>(std::max<std::int64_t>(count, 0));
    }

    void write(std::span<const std::int16_t> samples) override {
        if (stream_ == nullptr) return;
        const auto count = static_cast<std::int32_t>(samples.size() / channels_);
        if (AAudioStream_write(stream_, samples.data(), count, 0) != AAUDIO_ERROR_DISCONNECTED) return;
        // The user connected or removed headphones, thus Android has a different device now.
        const SoundFormat format = format_;
        close();
        open(format);
    }

private:
    AAudioStream* stream_ = nullptr;
    SoundFormat format_;
    std::size_t channels_ = 1;
};

}  // namespace

std::unique_ptr<SoundOutput> makeSoundOutput() {
    auto output = std::make_unique<AndroidOutput>();
    if (!output->test()) return nullptr;
    return output;
}

}  // namespace solidvnc::viewer
