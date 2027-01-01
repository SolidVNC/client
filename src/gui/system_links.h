// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <functional>
#include <optional>
#include <string>

namespace solidvnc::gui {

/**
 * Get the link that made macOS start the program. Other systems put it in the
 * command line, thus there the function gives nothing.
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

/**
 * Tell if macOS opens vnc:// links with SolidVNC.
 * @return Nothing on other systems, because they have their own setting.
 */
std::optional<bool> opensLinks();

/**
 * Select the program for vnc:// links on macOS.
 * @param on  True for SolidVNC, and false for Screen Sharing of macOS.
 * @return False if macOS refuses. The application must be on this computer.
 */
bool setOpensLinks(bool on);

}  // namespace solidvnc::gui
