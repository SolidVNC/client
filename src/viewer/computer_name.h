// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <string>

namespace solidvnc::viewer {

/** Get the name of this computer. It is "SolidVNC" if the system has no name. */
std::string computerName();

}  // namespace solidvnc::viewer
