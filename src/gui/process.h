// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <string>
#include <vector>

namespace solidvnc::gui {

/**
 * Start this program again. The new program continues when this one ends.
 * @param arguments  The arguments for the new program, as UTF-8 text.
 * @return False if the system cannot start the program.
 */
bool startProgram(const std::vector<std::string>& arguments);

}  // namespace solidvnc::gui
