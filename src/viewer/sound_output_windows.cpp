// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
// The sound device of Windows. All versions from Windows 95 have these functions.
#include <windows.h>
#include <mmsystem.h>

#include <deque>
#include <vector>

#include "viewer/sound_output.h"

namespace solidvnc::viewer {
namespace {

/** Plays sound with the "waveOut" functions. */
class WaveOutput final : public SoundOutput {
public:
    ~WaveOutput() override { close(); }

protected:
    bool open(const SoundFormat& format) override {
        channels_ = static_cast<std::size_t>(format.channels);
        WAVEFORMATEX wave{};
        wave.wFormatTag = WAVE_FORMAT_PCM;
        wave.nChannels = static_cast<WORD>(format.channels);
        wave.nSamplesPerSec = static_cast<DWORD>(format.rate);
        wave.wBitsPerSample = 16;
        wave.nBlockAlign = static_cast<WORD>(channels_ * sizeof(std::int16_t));
        wave.nAvgBytesPerSec = wave.nSamplesPerSec * wave.nBlockAlign;
        if (waveOutOpen(&device_, WAVE_MAPPER, &wave, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR) return true;
        device_ = nullptr;
        return false;
    }

    void close() noexcept override {
        if (device_ == nullptr) return;
        waveOutReset(device_);  // This gives all of the blocks back.
        for (Block& block : blocks_) waveOutUnprepareHeader(device_, &block.header, sizeof block.header);
        blocks_.clear();
        waveOutClose(device_);
        device_ = nullptr;
    }

    std::size_t waiting() override {
        while (!blocks_.empty() && (blocks_.front().header.dwFlags & WHDR_DONE) != 0) {
            waveOutUnprepareHeader(device_, &blocks_.front().header, sizeof(WAVEHDR));
            blocks_.pop_front();
        }
        std::size_t count = 0;
        for (const Block& block : blocks_) count += block.samples.size();
        return count / channels_;
    }

    void write(std::span<const std::int16_t> samples) override {
        // The device uses the address of the block. A deque does not move its contents.
        Block& block = blocks_.emplace_back();
        block.samples.assign(samples.begin(), samples.end());
        block.header.lpData = reinterpret_cast<LPSTR>(block.samples.data());
        block.header.dwBufferLength = static_cast<DWORD>(samples.size_bytes());
        if (waveOutPrepareHeader(device_, &block.header, sizeof block.header) != MMSYSERR_NOERROR) {
            blocks_.pop_back();
        } else if (waveOutWrite(device_, &block.header, sizeof block.header) != MMSYSERR_NOERROR) {
            waveOutUnprepareHeader(device_, &block.header, sizeof block.header);
            blocks_.pop_back();
        }
    }

private:
    /** Samples that the device plays. */
    struct Block {
        WAVEHDR header{};
        std::vector<std::int16_t> samples;
    };

    HWAVEOUT device_ = nullptr;
    std::size_t channels_ = 1;
    std::deque<Block> blocks_;
};

}  // namespace

std::unique_ptr<SoundOutput> makeSoundOutput() {
    auto output = std::make_unique<WaveOutput>();
    if (!output->test()) return nullptr;
    return output;
}

}  // namespace solidvnc::viewer
