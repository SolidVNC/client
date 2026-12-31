// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "viewer/connection_file.h"

namespace solidvnc::viewer {

/**
 * The saved computers of the user.
 *
 * Each computer has a different name. A capital letter and its small letter
 * are the same in names, in groups and in a search. All programs use one
 * file, thus each change reads the file again before it writes it.
 */
class ComputerList {
public:
    /** The computers. The key is the name in small letters. */
    using Computers = std::map<std::string, SavedConnection>;

    /**
     * Make an empty list. Call reload() to read the file.
     * @param path  The UTF-8 path of the file. docs/files.md gives the format.
     */
    explicit ComputerList(std::string path) : path_(std::move(path)) {}

    /**
     * Read the file if it changed. A file that is not there is an empty list.
     * @return True if the file changed.
     * @throws std::runtime_error  The file is damaged. The list stays as it
     *     was, and the next call does not examine the same text again.
     */
    bool reload();

    /** Get the number of computers. */
    std::size_t size() const noexcept { return computers_.size(); }

    /**
     * Find a computer.
     * @param name  The name.
     * @return The computer, or null. A change to the list makes the pointer invalid.
     */
    const SavedConnection* find(std::string_view name) const;

    /** Get the names of the groups in their sequence, each one time. */
    std::vector<std::string> groups() const;

    /**
     * Find the computers that contain each word of a text in the name, the
     * address or the group.
     * @param text   The words. An empty text finds all computers.
     * @param group  The only group to examine, or null for all of them. An
     *     empty name is for the computers without a group.
     * @return The computers in the sequence of their names. A change to the list makes the pointers invalid.
     */
    std::vector<const SavedConnection*> search(std::string_view text, const std::string* group = nullptr) const;

    /**
     * Find the computer that a person wants, from the text in the search box.
     * @param text  A name, an address or a search text.
     * @return The computer, or null if the text is a different address. A
     *     change to the list makes the pointer invalid.
     */
    const SavedConnection* guess(std::string_view text) const;

    /**
     * Add or change a computer, and save the list.
     * @param computer  The computer. If it has no name, its address is the name.
     * @param oldName   The name of the computer to replace, or empty for a new one.
     * @return The computer as it is in the list.
     * @throws std::invalid_argument  A value is not correct, or a different
     *     computer has the name. The message is for a person.
     * @throws std::runtime_error  The program cannot read or write the file.
     */
    const SavedConnection& put(SavedConnection computer, std::string_view oldName = {});

    /**
     * Delete a computer, and save the list.
     * @param name  The name.
     * @throws std::runtime_error  The program cannot read or write the file.
     */
    void remove(std::string_view name);

private:
    /**
     * Read the text of the file.
     * @param text  The text.
     * @throws std::runtime_error  The text is not correct.
     */
    Computers parse(const std::string& text) const;

    /**
     * Write a new list, and then use it.
     * @param computers  The new list.
     */
    void replace(Computers computers);

    std::string path_;
    std::string text_;  ///< The contents of the file at the last read or write.
    Computers computers_;
};

/** Get the path of the list for the user of this computer. */
std::string savedComputersPath();

}  // namespace solidvnc::viewer
