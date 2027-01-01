// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <functional>
#include <optional>
#include <string>

namespace solidvnc::gui {

/**
 * Get the link that made macOS start the program.
 *
 * macOS does not put a link in the command line. It sends an event after the
 * start, and also when the program already operates. In the second condition,
 * this function makes sure that the program starts again for each link.
 * Call it after the connection to the window system starts.
 *
 * @param takeEvents  Gets the waiting events of the window system. It does not wait.
 * @return The link, or nothing if the user started the program.
 */
std::optional<std::string> receiveLink(const std::function<void()>& takeEvents);

}  // namespace solidvnc::gui
