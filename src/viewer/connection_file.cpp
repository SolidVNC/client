// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/connection_file.h"

#include <algorithm>
#include <cctype>
#include <utility>

#include "solidvnc/base/files.h"
#include "solidvnc/record/recording_file.h"
#include "viewer/text_lines.h"

namespace solidvnc::viewer {
namespace {

constexpr std::string_view kAddress = "address";
constexpr std::string_view kName = "name";
constexpr std::string_view kGroup = "group";
constexpr std::string_view kSettingsFile = "settings.txt";
constexpr std::string_view kRecentFile = "recent.txt";
constexpr std::string_view kGatewayFile = "gateway.txt";

/**
 * Tell if a path has an extension. Capital letters are the same as small ones.
 * @param path       The path.
 * @param extension  The extension in small letters, with the period.
 */
bool hasExtension(std::string_view path, std::string_view extension) {
    if (path.size() <= extension.size()) return false;
    return std::equal(extension.begin(), extension.end(), path.end() - static_cast<std::ptrdiff_t>(extension.size()),
                      [](char a, char b) { return a == std::tolower(static_cast<unsigned char>(b)); });
}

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
    return std::any_of(std::begin(kConnectionExtensions), std::end(kConnectionExtensions),
                       [path](std::string_view extension) { return hasExtension(path, extension); });
}

bool isRecording(std::string_view path) { return hasExtension(path, record::kFileExtension); }

SettingsStore::SettingsStore(std::string directory, LockedSettings locked)
    : directory_(std::move(directory)), locked_(std::move(locked)), gateway_(loadGateway(joinPath(directory_, kGatewayFile))) {
    if (const auto text = readFile(joinPath(directory_, kSettingsFile))) {
        try {
            defaults_ = parseConnection(*text).options;
        } catch (const OptionError&) {
            // A damaged file must not prevent the start. The defaults replace it.
        }
    }
    locked_.apply(defaults_);
    locked_.apply(gateway_);
    if (const auto text = readFile(joinPath(directory_, kRecentFile))) {
        forEachLine(*text, [this](std::string_view line) {
            if (recent_.size() < kMaxRecent) recent_.emplace_back(line);
        });
    }
}

void SettingsStore::setDefaults(const ViewerOptions& options) {
    defaults_ = options;
    locked_.apply(defaults_);
    writeFile(joinPath(directory_, kSettingsFile), formatConnection({"", defaults_}));
}

void SettingsStore::setGateway(const GatewaySettings& gateway) {
    GatewaySettings changed = gateway;
    locked_.apply(changed);
    if (changed == gateway_) return;
    saveGateway(joinPath(directory_, kGatewayFile), changed);
    gateway_ = std::move(changed);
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
