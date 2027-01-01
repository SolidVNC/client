// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/sound_output.h"

#include <vector>

namespace solidvnc::viewer {
namespace {

/**
 * Get the number of samples of one channel in a time.
 * @param format        The format.
 * @param milliseconds  The time.
 */
std::size_t samplesIn(const SoundFormat& format, int milliseconds) {
    return static_cast<std::size_t>(format.rate) * static_cast<std::size_t>(milliseconds) / 1000;
}

}  // namespace

void SoundOutput::play(const SoundFormat& format, std::span<const std::int16_t> samples) {
    if (format != format_) {
        close();
        open_ = open(format);
        format_ = format;
    }
    if (!open_ || samples.empty()) return;
    const std::size_t count = waiting();
    if (count > samplesIn(format, kMaxMilliseconds)) return;
    if (count == 0) {
        // The sound starts, or the network was too slow.
        write(std::vector<std::int16_t>(samplesIn(format, kLeadMilliseconds) *
                                        static_cast<std::size_t>(format.channels)));
    }
    write(samples);
}

bool SoundOutput::test() {
    const bool good = open({});
    close();
    format_.reset();
    return good;
}

}  // namespace solidvnc::viewer
