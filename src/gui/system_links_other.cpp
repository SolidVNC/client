// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// Windows and Linux put a link or a file in the command line, and have a setting
// for the program that opens it. Refer to system_links.h.
#include "gui/system_links.h"

namespace solidvnc::gui {

std::vector<std::string> receiveArguments(const std::function<void()>&) { return {}; }

std::optional<bool> opensLinks() { return std::nullopt; }

bool setOpensLinks(bool) { return false; }

}  // namespace solidvnc::gui
