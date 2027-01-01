// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <algorithm>
#include <cstdint>
#include <ctime>
#include <string>
#include <string_view>
#include <utility>

#include "viewer/options.h"

/** Functions to read the text files of the program. */
namespace solidvnc::viewer {

/**
 * Remove the white space at the two ends of a text.
 * @param text  The text.
 */
inline std::string_view trim(std::string_view text) {
    constexpr std::string_view kSpace = " \t\r\n";
    const std::size_t first = text.find_first_not_of(kSpace);
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of(kSpace) - first + 1);
}

/**
 * Call a function for each line that is not empty.
 * @param text    The text. It can start with a UTF-8 byte order mark.
 * @param action  The function. Its parameter is the line.
 * @throws OptionError  The function did not accept a line. The message has the line number.
 */
template <class Action>
void forEachLine(std::string_view text, Action action) {
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
    for (int number = 1; !text.empty(); ++number) {
        const std::size_t end = std::min(text.find('\n'), text.size());
        const std::string_view line = trim(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
        try {
            if (!line.empty()) action(line);
        } catch (const OptionError& error) {
            throw OptionError("Line " + std::to_string(number) + ": " + error.what());
        }
    }
}

/**
 * Divide a line into its name and its value.
 * @param line  The line, for example "view-only = yes".
 * @throws OptionError  The line has no = character.
 */
inline std::pair<std::string_view, std::string_view> splitSetting(std::string_view line) {
    const std::size_t equals = line.find('=');
    if (equals == std::string_view::npos) throw OptionError("There is no = character.");
    return {trim(line.substr(0, equals)), trim(line.substr(equals + 1))};
}

/**
 * Prepare a text of the other computer with more than one line. The result has no control characters.
 * @param text       The text, with any type of line ends.
 * @param separator  The text between two lines of the result.
 */
std::string printableLines(std::string_view text, std::string_view separator);

/**
 * Write a time for the user, for example "2:05" or "1:02:05".
 * @param milliseconds  The time.
 */
std::string timeText(std::uint32_t milliseconds);

/**
 * Get the name for a new recording, for example "Office 2027-01-31 09.05.svr".
 * @param computer  The name of the computer. Characters that a file name cannot have become "_".
 * @param time      The local time.
 */
std::string recordingName(std::string_view computer, const std::tm& time);

}  // namespace solidvnc::viewer
