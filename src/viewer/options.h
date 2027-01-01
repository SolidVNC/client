// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace solidvnc::viewer {

/** How the remote picture fits in the window. */
enum class ScaleMode {
    Fit,     ///< Change the size of the picture to fit the window.
    Actual,  ///< Show each remote pixel as one local pixel, with scroll bars.
    Resize,  ///< Ask the server to change its screen to the size of the window.
};

/** The settings of a connection. The table in options.cpp gives each one a name. */
struct ViewerOptions {
    bool viewOnly = false;
    bool shared = true;
    bool fullScreen = false;
    bool clipboard = true;
    bool sound = true;
    bool video = true;
    bool chat = true;
    bool files = true;
    bool printing = true;
    bool singleSignOn = true;
    bool require256Bit = false;
    bool preview = true;
    ScaleMode scaling = ScaleMode::Fit;
    std::string encoding = "auto";

    bool operator==(const ViewerOptions&) const = default;
};

/** A wrong option name or option value. The message is for a person. */
class OptionError : public std::invalid_argument {
    using std::invalid_argument::invalid_argument;
};

/**
 * One option.
 *
 * The command line, the connection files and the saved settings all use
 * this description. Thus a new option needs only one new table row.
 */
struct OptionInfo {
    using Member = std::variant<bool ViewerOptions::*, ScaleMode ViewerOptions::*,
                                std::string ViewerOptions::*>;

    const char* name;
    Member member;
    const char* help;
};

/** Get all of the options. */
const std::vector<OptionInfo>& optionTable();

/**
 * Find an option.
 * @param name  The name.
 * @return The option, or null if there is no such option.
 */
const OptionInfo* findOption(std::string_view name);

/**
 * Change one option.
 * @param options  The settings to change.
 * @param info     The option.
 * @param value    The new value as text.
 * @throws OptionError  The value is not correct.
 */
void setOption(ViewerOptions& options, const OptionInfo& info, std::string_view value);

/**
 * Get the value of one option as text.
 * @param options  The settings.
 * @param info     The option.
 */
std::string getOption(const ViewerOptions& options, const OptionInfo& info);

/**
 * Get the text values that an option can have.
 * @param info  The option.
 */
std::vector<std::string> optionValues(const OptionInfo& info);

/**
 * Get the encodings to offer to the server.
 * @param name  The value of the encoding option.
 * @return The encoding numbers. The list is empty for "auto".
 */
std::vector<std::int32_t> encodingList(std::string_view name);

}  // namespace solidvnc::viewer
