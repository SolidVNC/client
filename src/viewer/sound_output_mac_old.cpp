// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
// The sound device of Mac OS X before version 10.5, which has no audio queues.
#include <AudioUnit/AudioUnit.h>
#include <CoreServices/CoreServices.h>

#include <algorithm>
#include <deque>
#include <mutex>

#include "viewer/sound_output.h"

namespace solidvnc::viewer {
namespace {

/** Plays sound with the audio unit of the default sound device. */
class UnitOutput final : public SoundOutput {
public:
    ~UnitOutput() override { close(); }

protected:
    bool open(const SoundFormat& format) override {
        ComponentDescription wanted{};
        wanted.componentType = kAudioUnitType_Output;
        wanted.componentSubType = kAudioUnitSubType_DefaultOutput;
        wanted.componentManufacturer = kAudioUnitManufacturer_Apple;
        const Component component = FindNextComponent(nullptr, &wanted);
        if (component == nullptr || OpenAComponent(component, &unit_) != noErr) {
            unit_ = nullptr;
            return false;
        }
        channels_ = static_cast<std::size_t>(format.channels);
        if (prepare(format) && AudioUnitInitialize(unit_) == noErr && AudioOutputUnitStart(unit_) == noErr) return true;
        close();
        return false;
    }

    void close() noexcept override {
        if (unit_ != nullptr) {
            // After this, there are no more calls of fill().
            AudioOutputUnitStop(unit_);
            AudioUnitUninitialize(unit_);
            CloseComponent(unit_);
        }
        unit_ = nullptr;
        samples_.clear();
    }

    std::size_t waiting() override {
        const std::lock_guard lock(mutex_);
        return samples_.size() / channels_;
    }

    void write(std::span<const std::int16_t> samples) override {
        const std::lock_guard lock(mutex_);
        samples_.insert(samples_.end(), samples.begin(), samples.end());
    }

private:
    /**
     * Tell the audio unit the format, and the function that supplies the samples.
     * @param format  The format. The unit converts it for the device.
     * @return False if the unit cannot use them.
     */
    bool prepare(const SoundFormat& format) {
        AudioStreamBasicDescription description{};
        description.mSampleRate = format.rate;
        description.mFormatID = kAudioFormatLinearPCM;
        description.mFormatFlags = static_cast<UInt32>(kAudioFormatFlagsNativeEndian) |
                                   kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
        description.mBitsPerChannel = 16;
        description.mChannelsPerFrame = static_cast<UInt32>(format.channels);
        description.mFramesPerPacket = 1;
        description.mBytesPerFrame = static_cast<UInt32>(sizeof(std::int16_t)) * description.mChannelsPerFrame;
        description.mBytesPerPacket = description.mBytesPerFrame;
        AURenderCallbackStruct callback{};
        callback.inputProc = fill;
        callback.inputProcRefCon = this;
        return AudioUnitSetProperty(unit_, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &description,
                                    sizeof description) == noErr &&
               AudioUnitSetProperty(unit_, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &callback,
                                    sizeof callback) == noErr;
    }

    /**
     * Supply samples to the device. If there are not sufficient samples, the remainder is silent.
     * @param self    The UnitOutput.
     * @param frames  The number of samples for each channel.
     * @param data    The place for the samples.
     */
    static OSStatus fill(void* self, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 frames,
                         AudioBufferList* data) {
        auto& output = *static_cast<UnitOutput*>(self);
        auto* const target = static_cast<std::int16_t*>(data->mBuffers[0].mData);
        const std::size_t wanted = frames * output.channels_;
        const std::lock_guard lock(output.mutex_);
        const std::size_t count = std::min(wanted, output.samples_.size());
        const auto end = output.samples_.begin() + static_cast<std::ptrdiff_t>(count);
        std::fill(std::copy(output.samples_.begin(), end, target), target + wanted, std::int16_t{0});
        output.samples_.erase(output.samples_.begin(), end);
        return noErr;
    }

    AudioUnit unit_ = nullptr;
    std::size_t channels_ = 1;
    std::mutex mutex_;                  ///< Protects samples_ from the thread of the device.
    std::deque<std::int16_t> samples_;  ///< The samples that the device did not get yet.
};

}  // namespace

std::unique_ptr<SoundOutput> makeSoundOutput() {
    auto output = std::make_unique<UnitOutput>();
    if (!output->test()) return nullptr;
    return output;
}

}  // namespace solidvnc::viewer
