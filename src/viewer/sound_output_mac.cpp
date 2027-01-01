// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
// The sound device of macOS.
#include <AudioToolbox/AudioToolbox.h>

#include <atomic>
#include <cstring>

#include "viewer/sound_output.h"

namespace solidvnc::viewer {
namespace {

/** Plays sound with an audio queue. */
class QueueOutput final : public SoundOutput {
public:
    ~QueueOutput() override { close(); }

protected:
    bool open(const SoundFormat& format) override {
        AudioStreamBasicDescription description{};
        description.mSampleRate = format.rate;
        description.mFormatID = kAudioFormatLinearPCM;
        description.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
        description.mBitsPerChannel = 16;
        description.mChannelsPerFrame = static_cast<UInt32>(format.channels);
        description.mFramesPerPacket = 1;
        description.mBytesPerFrame = static_cast<UInt32>(sizeof(std::int16_t)) * description.mChannelsPerFrame;
        description.mBytesPerPacket = description.mBytesPerFrame;
        frameSize_ = description.mBytesPerFrame;
        // Without a run loop, the queue calls played() from its own thread.
        if (AudioQueueNewOutput(&description, played, this, nullptr, nullptr, 0, &queue_) != noErr) {
            queue_ = nullptr;
            return false;
        }
        if (AudioQueueStart(queue_, nullptr) == noErr) return true;
        close();
        return false;
    }

    void close() noexcept override {
        // This waits for the last call of played(), and releases the buffers.
        if (queue_ != nullptr) AudioQueueDispose(queue_, true);
        queue_ = nullptr;
        waitingBytes_ = 0;
    }

    std::size_t waiting() override { return waitingBytes_ / frameSize_; }

    void write(std::span<const std::int16_t> samples) override {
        const auto size = static_cast<UInt32>(samples.size_bytes());
        AudioQueueBufferRef buffer = nullptr;
        if (AudioQueueAllocateBuffer(queue_, size, &buffer) != noErr) return;
        std::memcpy(buffer->mAudioData, samples.data(), size);
        buffer->mAudioDataByteSize = size;
        waitingBytes_ += size;
        if (AudioQueueEnqueueBuffer(queue_, buffer, 0, nullptr) != noErr) {
            waitingBytes_ -= size;
            AudioQueueFreeBuffer(queue_, buffer);
        }
    }

private:
    /**
     * The device does not need a buffer anymore.
     * @param self    The QueueOutput.
     * @param queue   The queue.
     * @param buffer  The buffer.
     */
    static void played(void* self, AudioQueueRef queue, AudioQueueBufferRef buffer) {
        static_cast<QueueOutput*>(self)->waitingBytes_ -= buffer->mAudioDataByteSize;
        AudioQueueFreeBuffer(queue, buffer);
    }

    AudioQueueRef queue_ = nullptr;
    std::size_t frameSize_ = 1;
    std::atomic<std::size_t> waitingBytes_{0};
};

}  // namespace

std::unique_ptr<SoundOutput> makeSoundOutput() {
    auto output = std::make_unique<QueueOutput>();
    if (!output->test()) return nullptr;
    return output;
}

}  // namespace solidvnc::viewer
