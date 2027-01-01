// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "viewer/server_address.h"

namespace solidvnc::viewer {

/** The argument before a link. The system adds it when the user opens a link. */
inline constexpr std::string_view kLinkArgument = "--link";

/**
 * Read a link, for example "vnc://office-pc:5901".
 *
 * Any web page can contain a link. Thus the function uses only the computer
 * and the port, and ignores names, passwords and settings. A number after the
 * computer is always a port, and never a display.
 *
 * @param link  The link. "rdp://full%20address=s:office-pc:3389" is also correct.
 * @throws std::invalid_argument  The link is not correct. The message is for a
 *     person, and contains no text from the link.
 */
ServerAddress parseLink(std::string_view link);

/**
 * Get the link from the arguments of the program.
 *
 * A link with a quotation mark can add arguments to the command line. Thus no
 * other arguments are permitted together with a link.
 *
 * @param arguments  The arguments, without the program name.
 * @return The link, or nothing if the arguments do not start with "--link".
 * @throws std::invalid_argument  There is not exactly one argument after "--link".
 */
std::optional<std::string> linkFromArguments(const std::vector<std::string>& arguments);

}  // namespace solidvnc::viewer
