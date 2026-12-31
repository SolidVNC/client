// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "viewer/options.h"

namespace solidvnc::viewer {

/** The file name extension of a connection file. */
inline constexpr std::string_view kConnectionExtension = ".solidvnc";

/** A computer and the settings to connect to it. */
struct SavedConnection {
    std::string address;
    ViewerOptions options;

    bool operator==(const SavedConnection&) const = default;
};

/**
 * Read the text of a connection file. docs/files.md gives the format.
 * @param text      The text.
 * @param defaults  The settings that the text does not have to give.
 * @throws OptionError  The text is not correct. The message has the line number.
 */
SavedConnection parseConnection(std::string_view text, const ViewerOptions& defaults = {});

/**
 * Make the text of a connection file.
 * @param connection  The computer and the settings. An empty address is not written.
 */
std::string formatConnection(const SavedConnection& connection);

/**
 * Tell if a path is the path of a connection file.
 * @param path  The path.
 */
bool isConnectionFile(std::string_view path);

/** Keeps the default settings and the last computers of the user. */
class SettingsStore {
public:
    /** The maximum number of addresses in the list. */
    static constexpr std::size_t kMaxRecent = 10;

    /**
     * Read the settings. A file that is not there gives the defaults.
     * @param directory  The directory of the files.
     */
    explicit SettingsStore(std::string directory);

    /** Get the settings for a new connection. */
    const ViewerOptions& defaults() const noexcept { return defaults_; }

    /**
     * Change and save the settings for a new connection.
     * @param options  The settings.
     */
    void setDefaults(const ViewerOptions& options);

    /** Get the last addresses. The first one is the newest. */
    const std::vector<std::string>& recent() const noexcept { return recent_; }

    /**
     * Put an address at the start of the list, and save the list.
     * @param address  The address.
     */
    void addRecent(const std::string& address);

    /** Delete all of the addresses. */
    void clearRecent();

private:
    /** Write the list of addresses to its file. */
    void saveRecent() const;

    std::string directory_;
    ViewerOptions defaults_;
    std::vector<std::string> recent_;
};

}  // namespace solidvnc::viewer
