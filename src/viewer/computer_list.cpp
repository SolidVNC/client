// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/computer_list.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "solidvnc/base/endpoint.h"
#include "solidvnc/base/files.h"
#include "viewer/server_address.h"
#include "viewer/text_lines.h"
#include "viewer/unicode.h"

namespace solidvnc::viewer {
namespace {

/**
 * Read the text of the file.
 * @param text  The text.
 * @throws OptionError  The text is not correct.
 */
ComputerList::Computers parseList(std::string_view text) {
    ComputerList::Computers result;
    SavedConnection* computer = nullptr;
    forEachLine(text, [&](std::string_view line) {
        if (line.front() == '#') return;
        if (line.front() == '[' && line.back() == ']') {
            const std::string_view name = trim(line.substr(1, line.size() - 2));
            if (name.empty()) throw OptionError("The computer has no name.");
            const auto [entry, isNew] = result.try_emplace(foldCase(name));
            if (!isNew) throw OptionError("A different computer has the same name.");
            computer = &entry->second;
            computer->name = name;
            return;
        }
        if (computer == nullptr) throw OptionError("There is no [name] before this line.");
        const auto [name, value] = splitSetting(line);
        // The name is already in the brackets.
        if (name != "name") setConnectionValue(*computer, name, value);
    });
    return result;
}

/**
 * Make the text of the file.
 * @param computers  The computers.
 */
std::string formatList(const ComputerList::Computers& computers) {
    // A person can read a short file more easily, thus omit the usual options.
    const ViewerOptions usual;
    std::string text;
    for (auto [key, computer] : computers) {
        text.append(text.empty() ? "[" : "\n[").append(computer.name).append("]\n");
        computer.name.clear();
        text += formatConnection(computer, &usual);
    }
    return text;
}

/**
 * Remove the white space around a value, and examine it.
 * @param value  The value.
 * @throws std::invalid_argument  The value has a control character, for
 *     example the end of a line. The file cannot keep it.
 */
void clean(std::string& value) {
    value = std::string(trim(value));
    if (std::any_of(value.begin(), value.end(), [](unsigned char c) { return c < 0x20 || c == 0x7F; })) {
        throw std::invalid_argument("A name can have only one line of text.");
    }
}

}  // namespace

bool ComputerList::reload() {
    std::string text = readFile(path_).value_or("");
    if (text == text_) return false;
    text_ = std::move(text);
    computers_ = parse(text_);
    return true;
}

ComputerList::Computers ComputerList::parse(const std::string& text) const {
    try {
        return parseList(text);
    } catch (const OptionError& error) {
        throw std::runtime_error("The file " + path_ + " is damaged. " + error.what());
    }
}

const SavedConnection* ComputerList::find(std::string_view name) const {
    const auto found = computers_.find(foldCase(name));
    return found == computers_.end() ? nullptr : &found->second;
}

std::vector<std::string> ComputerList::groups() const {
    std::map<std::string, std::string> names;
    for (const auto& [key, computer] : computers_) {
        if (!computer.group.empty()) names.try_emplace(foldCase(computer.group), computer.group);
    }
    std::vector<std::string> result;
    for (auto& [key, name] : names) result.push_back(std::move(name));
    return result;
}

std::vector<const SavedConnection*> ComputerList::search(std::string_view text, const std::string* group) const {
    std::vector<std::string> words;
    const std::string folded = foldCase(text);
    for (std::string_view rest = trim(folded); !rest.empty(); rest = trim(rest.substr(words.back().size()))) {
        words.emplace_back(rest.substr(0, rest.find(' ')));
    }
    const std::string wanted = group == nullptr ? "" : foldCase(*group);
    std::vector<const SavedConnection*> result;
    for (const auto& [key, computer] : computers_) {
        if (group != nullptr && foldCase(computer.group) != wanted) continue;
        // The line feed prevents a word that starts in one value and ends in the next one.
        const std::string all =
            words.empty() ? "" : foldCase(computer.name + '\n' + computer.address + '\n' + computer.group);
        if (std::all_of(words.begin(), words.end(),
                        [&](const std::string& word) { return all.find(word) != std::string::npos; })) {
            result.push_back(&computer);
        }
    }
    return result;
}

const SavedConnection* ComputerList::guess(std::string_view text) const {
    text = trim(text);
    if (const SavedConnection* named = find(text)) return named;
    const std::string folded = foldCase(text);
    const auto found = search(text);
    for (const SavedConnection* computer : found) {
        if (foldCase(computer->address) == folded) return computer;
    }
    // "10.0.0.5" is a full address, also if the list has "10.0.0.50".
    if (found.empty() || text.find_first_of(".:") != std::string_view::npos) return nullptr;
    return found.front();
}

const SavedConnection& ComputerList::put(SavedConnection computer, std::string_view oldName) {
    clean(computer.address);
    clean(computer.name);
    clean(computer.group);
    if (computer.address.empty()) throw std::invalid_argument("Type the name or the address of a computer.");
    parseServerAddress(computer.address);
    if (computer.name.empty()) computer.name = computer.address;
    // On the command line, this character starts an option.
    if (computer.name.front() == '-') throw std::invalid_argument("A name cannot start with a hyphen.");

    // A different program can change the file at any time.
    Computers next = parse(readFile(path_).value_or(""));
    if (!oldName.empty()) next.erase(foldCase(oldName));
    const std::string key = foldCase(computer.name);
    if (next.contains(key)) {
        throw std::invalid_argument("There is already a computer with the name \"" + computer.name + "\".");
    }
    next.emplace(key, std::move(computer));
    replace(std::move(next));
    return computers_.at(key);
}

void ComputerList::remove(std::string_view name) {
    Computers next = parse(readFile(path_).value_or(""));
    next.erase(foldCase(name));
    replace(std::move(next));
}

void ComputerList::replace(Computers computers) {
    std::string text = formatList(computers);
    writeFile(path_, text);
    text_ = std::move(text);
    computers_ = std::move(computers);
}

std::string savedComputersPath() { return joinPath(settingsDirectory(), "computers.txt"); }

}  // namespace solidvnc::viewer
