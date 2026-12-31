// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <optional>
#include <string>
#include <string_view>

/** File functions that accept UTF-8 paths on all systems, Windows 95 included. */
namespace solidvnc::viewer {

/**
 * Read a full file.
 * @param path  The UTF-8 path.
 * @return The contents, or nothing if the program cannot read the file.
 */
std::optional<std::string> readFile(const std::string& path);

/**
 * Write a full file. A failure does not damage the old file.
 * @param path      The UTF-8 path.
 * @param contents  The new contents.
 * @throws std::runtime_error  The program cannot write the file.
 */
void writeFile(const std::string& path, std::string_view contents);

/**
 * Delete a file. The function does nothing if there is no file.
 * @param path  The UTF-8 path.
 */
void removeFile(const std::string& path);

/**
 * Make one directory. On macOS and Linux, only this user can open it.
 * @param path  The UTF-8 path. A directory that is there does not change.
 */
void makeDirectory(const std::string& path);

/**
 * Get the directory for the settings, and make it if necessary.
 *
 * The environment variable SOLIDVNC_CONFIG_DIR replaces the default of the
 * system. docs/files.md gives the defaults.
 */
std::string settingsDirectory();

/**
 * Join a directory and a file name.
 * @param directory  The directory.
 * @param name       The name in the directory.
 */
std::string joinPath(const std::string& directory, std::string_view name);

/**
 * Get an environment variable as UTF-8 text.
 * @param name  The name.
 * @return The value, or an empty text.
 */
std::string environment(const char* name);

}  // namespace solidvnc::viewer
