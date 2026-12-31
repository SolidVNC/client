// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <string>
#include <string_view>
#include <vector>

/** Text input and arguments for a console program. */
namespace solidvnc::viewer {

/**
 * Get the arguments of the program as UTF-8 text.
 * @param count   The number of arguments of main().
 * @param values  The arguments of main().
 * @return The arguments without the program name.
 */
std::vector<std::string> consoleArguments(int count, char** values);

/** Tell if a person can type in the console. */
bool consoleIsInteractive();

/**
 * Replace the control characters in a text from a different computer. They
 * can operate the terminal, for example change its title.
 * @param text  The UTF-8 text.
 * @return The text with a question mark for each control character. Tabs and
 *     line feeds stay.
 */
std::string printable(std::string_view text);

/**
 * Ask the user for one line of text.
 * @param prompt  The question.
 * @param secret  True to hide the text, for example a password.
 */
std::string askConsole(const std::string& prompt, bool secret);

/**
 * If the system has no random numbers, make them from the keys of the user.
 * Refer to solidvnc/tls/random.h. The function does nothing if no person can
 * type in the console.
 */
void prepareRandomNumbers();

}  // namespace solidvnc::viewer
