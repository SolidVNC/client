// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/connection_file.h"

#include <algorithm>
#include <cctype>
#include <utility>

#include "viewer/files.h"

namespace solidvnc::viewer {
namespace {

constexpr std::string_view kAddress = "address";
constexpr std::string_view kSettingsFile = "settings.txt";
constexpr std::string_view kRecentFile = "recent.txt";

/**
 * Remove the white space at the two ends of a text.
 * @param text  The text.
 */
std::string_view trim(std::string_view text) {
    constexpr std::string_view kSpace = " \t\r\n";
    const std::size_t first = text.find_first_not_of(kSpace);
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of(kSpace) - first + 1);
}

/**
 * Call a function for each line that is not empty.
 * @param text    The text. It can start with a UTF-8 byte order mark.
 * @param action  The function. Its parameters are the line and the line number.
 */
template <class Action>
void forEachLine(std::string_view text, Action action) {
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
    for (int number = 1; !text.empty(); ++number) {
        const std::size_t end = std::min(text.find('\n'), text.size());
        const std::string_view line = trim(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
        if (!line.empty()) action(line, number);
    }
}

}  // namespace

SavedConnection parseConnection(std::string_view text, const ViewerOptions& defaults) {
    SavedConnection result{"", defaults};
    forEachLine(text, [&](std::string_view line, int number) {
        if (line.front() == '#') return;
        const std::size_t equals = line.find('=');
        try {
            if (equals == std::string_view::npos) throw OptionError("There is no = character.");
            const std::string_view name = trim(line.substr(0, equals));
            const std::string_view value = trim(line.substr(equals + 1));
            if (name == kAddress) {
                result.address = value;
            } else if (const OptionInfo* info = findOption(name)) {
                setOption(result.options, *info, value);
            }
            // A newer version can have more options, thus an unknown name is not an error.
        } catch (const OptionError& error) {
            throw OptionError("Line " + std::to_string(number) + ": " + error.what());
        }
    });
    return result;
}

std::string formatConnection(const SavedConnection& connection) {
    std::string text;
    const auto add = [&text](std::string_view name, std::string_view value) {
        text.append(name).append(" = ").append(value).append("\n");
    };
    if (!connection.address.empty()) add(kAddress, connection.address);
    for (const OptionInfo& info : optionTable()) add(info.name, getOption(connection.options, info));
    return text;
}

bool isConnectionFile(std::string_view path) {
    if (path.size() <= kConnectionExtension.size()) return false;
    const std::string_view end = path.substr(path.size() - kConnectionExtension.size());
    return std::equal(end.begin(), end.end(), kConnectionExtension.begin(), [](char a, char b) {
        return std::tolower(static_cast<unsigned char>(a)) == b;
    });
}

SettingsStore::SettingsStore(std::string directory) : directory_(std::move(directory)) {
    if (const auto text = readFile(joinPath(directory_, kSettingsFile))) {
        try {
            defaults_ = parseConnection(*text).options;
        } catch (const OptionError&) {
            // A damaged file must not prevent the start. The defaults replace it.
        }
    }
    if (const auto text = readFile(joinPath(directory_, kRecentFile))) {
        forEachLine(*text, [this](std::string_view line, int) {
            if (recent_.size() < kMaxRecent) recent_.emplace_back(line);
        });
    }
}

void SettingsStore::setDefaults(const ViewerOptions& options) {
    defaults_ = options;
    writeFile(joinPath(directory_, kSettingsFile), formatConnection({"", options}));
}

void SettingsStore::addRecent(const std::string& address) {
    std::erase(recent_, address);
    recent_.insert(recent_.begin(), address);
    if (recent_.size() > kMaxRecent) recent_.resize(kMaxRecent);
    saveRecent();
}

void SettingsStore::clearRecent() {
    recent_.clear();
    saveRecent();
}

void SettingsStore::saveRecent() const {
    std::string text;
    for (const std::string& address : recent_) text.append(address).append("\n");
    writeFile(joinPath(directory_, kRecentFile), text);
}

}  // namespace solidvnc::viewer
