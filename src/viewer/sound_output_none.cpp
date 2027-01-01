// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
// This system has no sound device that the program can use.
#include "viewer/sound_output.h"

namespace solidvnc::viewer {

std::unique_ptr<SoundOutput> makeSoundOutput() { return nullptr; }

}  // namespace solidvnc::viewer
