// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

#include "solidvnc/base/sound.h"

namespace solidvnc::viewer {

/**
 * Plays the sound of the remote computer.
 *
 * The functions never wait for the sound device. If the samples come too fast,
 * the object ignores some of them. Thus the sound stays near the picture.
 *
 * Each system has a class that operates its sound device.
 */
class SoundOutput {
public:
    /** The sound that the device gets before the first samples. It covers small delays of the network. */
    static constexpr int kLeadMilliseconds = 80;

    /** The maximum sound in the device before the object ignores new samples. */
    static constexpr int kMaxMilliseconds = 400;

    SoundOutput() = default;
    SoundOutput(const SoundOutput&) = delete;
    SoundOutput& operator=(const SoundOutput&) = delete;
    virtual ~SoundOutput() = default;

    /**
     * Play samples after those of the calls before.
     * @param format   The format. It can change at each call.
     * @param samples  The samples.
     */
    void play(const SoundFormat& format, std::span<const std::int16_t> samples);

    /** Tell if this computer has a device that can play sound now. */
    bool test();

protected:
    /**
     * Open the device. It is closed before the call.
     * @param format  The format of the samples.
     * @return False if the device cannot play the format.
     */
    virtual bool open(const SoundFormat& format) = 0;

    /** Stop the sound, and close the device. It can be closed already. */
    virtual void close() noexcept = 0;

    /** Get the number of samples for each channel that the device did not play yet. */
    virtual std::size_t waiting() = 0;

    /**
     * Give samples to the device, without a delay.
     * @param samples  The samples.
     */
    virtual void write(std::span<const std::int16_t> samples) = 0;

private:
    std::optional<SoundFormat> format_;  ///< The format of the last call.
    bool open_ = false;                  ///< False if the device cannot play format_.
};

/** Get the sound device of this computer, or null if there is none. */
std::unique_ptr<SoundOutput> makeSoundOutput();

}  // namespace solidvnc::viewer
