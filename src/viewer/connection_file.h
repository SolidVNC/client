// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "viewer/gateway.h"
#include "viewer/locked_settings.h"
#include "viewer/options.h"

namespace solidvnc::viewer {

/**
 * The file name extensions of a connection file. DOS shows only the first
 * three characters of an extension.
 */
inline constexpr std::string_view kConnectionExtensions[] = {
    ".solidvnc",
#ifdef __MSDOS__
    ".sol",
#endif
};

/** A computer and the settings to connect to it. */
struct SavedConnection {
    std::string address;
    ViewerOptions options;
    std::string name{};   ///< The name in the list of saved computers, or empty.
    std::string group{};  ///< The group in this list, or empty.
    bool recording = false;  ///< The address is the path of a recording. Only the user can set this, and no file.
    bool wake = false;       ///< Start the computer over the network first. Only the user can set this, and no file.

    /** Get the text that identifies the computer for the user. */
    const std::string& label() const noexcept { return name.empty() ? address : name; }

    bool operator==(const SavedConnection&) const = default;
};

/**
 * Change one value of a connection. The function ignores an unknown name.
 * @param connection  The connection to change.
 * @param name        The name in a connection file, for example "address".
 * @param value       The new value.
 * @throws OptionError  The value is not correct.
 */
void setConnectionValue(SavedConnection& connection, std::string_view name, std::string_view value);

/**
 * Read the text of a connection file. docs/files.md gives the format.
 * @param text      The text.
 * @param defaults  The settings that the text does not have to give.
 * @throws OptionError  The text is not correct. The message has the line number.
 */
SavedConnection parseConnection(std::string_view text, const ViewerOptions& defaults = {});

/**
 * Read a connection file. A stranger can make such a file, thus it cannot
 * switch off the option "require-256-bit" of the user.
 * @param path      The path of the file.
 * @param defaults  The settings that the file does not have to give.
 * @throws OptionError  Cannot read the file, or its text is not correct.
 */
SavedConnection openConnectionFile(const std::string& path, const ViewerOptions& defaults);

/**
 * Make the text of a connection file.
 * @param connection  The computer and the settings. An empty address, name or group is not written.
 * @param omit        If this is not null, write only the options that are different from these.
 */
std::string formatConnection(const SavedConnection& connection, const ViewerOptions* omit = nullptr);

/**
 * Tell if a path is the path of a connection file.
 * @param path  The path.
 */
bool isConnectionFile(std::string_view path);

/**
 * Tell if a path is the path of a recording.
 * @param path  The path.
 */
bool isRecording(std::string_view path);

/** Keeps the default settings and the last computers of the user. */
class SettingsStore {
public:
    /** The maximum number of addresses in the list. */
    static constexpr std::size_t kMaxRecent = 10;

    /**
     * Read the settings. A file that is not there gives the defaults.
     * @param directory  The directory of the files.
     * @param locked     The settings that win over the files.
     */
    explicit SettingsStore(std::string directory, LockedSettings locked = LockedSettings());

    /** Get the settings that the user cannot change. */
    const LockedSettings& locked() const noexcept { return locked_; }

    /** Get the settings for a new connection. */
    const ViewerOptions& defaults() const noexcept { return defaults_; }

    /**
     * Change and save the settings for a new connection.
     * @param options  The settings.
     */
    void setDefaults(const ViewerOptions& options);

    /** Get the gateway that finds the computers with a code. */
    const GatewaySettings& gateway() const noexcept { return gateway_; }

    /**
     * Change and save the gateway.
     * @param gateway  The gateway. An empty address is correct.
     */
    void setGateway(const GatewaySettings& gateway);

    /** Get the last addresses, or the names of saved computers. The first one is the newest. */
    const std::vector<std::string>& recent() const noexcept { return recent_; }

    /**
     * Put an address at the start of the list, and save the list.
     * @param address  The address, or the name of a saved computer.
     */
    void addRecent(const std::string& address);

    /** Delete all of the addresses. */
    void clearRecent();

private:
    /** Write the list of addresses to its file. */
    void saveRecent() const;

    std::string directory_;
    LockedSettings locked_;
    ViewerOptions defaults_;
    GatewaySettings gateway_;
    std::vector<std::string> recent_;
};

}  // namespace solidvnc::viewer
