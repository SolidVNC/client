// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/connection_file.h"

#include <algorithm>
#include <cctype>
#include <utility>

#include "viewer/files.h"
#include "viewer/text_lines.h"

namespace solidvnc::viewer {
namespace {

constexpr std::string_view kAddress = "address";
constexpr std::string_view kName = "name";
constexpr std::string_view kGroup = "group";
constexpr std::string_view kSettingsFile = "settings.txt";
constexpr std::string_view kRecentFile = "recent.txt";

}  // namespace

void setConnectionValue(SavedConnection& connection, std::string_view name, std::string_view value) {
    if (name == kAddress) {
        connection.address = value;
    } else if (name == kName) {
        connection.name = value;
    } else if (name == kGroup) {
        connection.group = value;
    } else if (const OptionInfo* info = findOption(name)) {
        setOption(connection.options, *info, value);
    }
    // A newer version can have more options, thus an unknown name is not an error.
}

SavedConnection parseConnection(std::string_view text, const ViewerOptions& defaults) {
    SavedConnection result{"", defaults};
    forEachLine(text, [&](std::string_view line) {
        if (line.front() == '#') return;
        const auto [name, value] = splitSetting(line);
        setConnectionValue(result, name, value);
    });
    return result;
}

SavedConnection openConnectionFile(const std::string& path, const ViewerOptions& defaults) {
    const auto text = readFile(path);
    if (!text) throw OptionError("Cannot read the file " + path + ".");
    SavedConnection connection = parseConnection(*text, defaults);
    connection.options.require256Bit |= defaults.require256Bit;
    return connection;
}

std::string formatConnection(const SavedConnection& connection, const ViewerOptions* omit) {
    std::string text;
    const auto add = [&text](std::string_view name, std::string_view value) {
        text.append(name).append(" = ").append(value).append("\n");
    };
    if (!connection.name.empty()) add(kName, connection.name);
    if (!connection.group.empty()) add(kGroup, connection.group);
    if (!connection.address.empty()) add(kAddress, connection.address);
    for (const OptionInfo& info : optionTable()) {
        const std::string value = getOption(connection.options, info);
        if (omit == nullptr || value != getOption(*omit, info)) add(info.name, value);
    }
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
        forEachLine(*text, [this](std::string_view line) {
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
