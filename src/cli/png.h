// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <string>

#include "solidvnc/base/framebuffer.h"

namespace solidvnc::viewer {

/**
 * Make a PNG file from a picture.
 * @param picture  The picture. It must not be empty.
 * @return The contents of the file.
 */
std::string encodePng(const Framebuffer& picture);

}  // namespace solidvnc::viewer
