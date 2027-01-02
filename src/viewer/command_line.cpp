// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/command_line.h"

#include <algorithm>

#include "solidvnc/base/files.h"

namespace solidvnc::viewer {

std::string quoteArgument(std::string_view argument) {
    std::string out = "\"";
    std::size_t backslashes = 0;
    for (const char c : argument) {
        // Before a quotation mark, two backslashes stand for one.
        if (c == '"') out.append(backslashes + 1, '\\');
        backslashes = c == '\\' ? backslashes + 1 : 0;
        out.push_back(c);
    }
    return out.append(backslashes, '\\').append("\"");
}

std::string CommandLine::Value::required() {
    if (attached_) return *attached_;
    if (next_ == arguments_.size()) {
        throw OptionError("The option --" + std::string(name_) + " needs a value.");
    }
    return arguments_[next_++];
}

void CommandLine::parse(const std::vector<std::string>& arguments) {
    for (std::size_t next = 0; next < arguments.size();) {
        const std::string& argument = arguments[next++];
        if (!argument.starts_with("--") || argument.size() == 2) {
            readTarget(argument);
            continue;
        }
        const std::size_t equals = argument.find('=');
        const std::string name = argument.substr(2, equals == std::string::npos ? equals : equals - 2);
        std::optional<std::string> attached;
        if (equals != std::string::npos) attached = argument.substr(equals + 1);
        Value value(name, std::move(attached), arguments, next);
        if (!readOption(name, value)) throw OptionError("The option --" + name + " is not known.");
    }
    // An option wins over a connection file, also when the file comes later.
    for (const auto& [info, value] : overrides_) setOption(connection_.options, *info, value);
    connection_.wake = wake_;
}

bool CommandLine::readOption(std::string_view name, Value& value) {
    if (name == "help") return help_ = true;
    if (name == "version") return version_ = true;
    if (name == "wake") return wake_ = true;
    const OptionInfo* info = findOption(name);
    if (info == nullptr) return false;
    const bool isSwitch = std::holds_alternative<bool ViewerOptions::*>(info->member);
    // A switch without a value is on: --view-only is the same as --view-only=yes.
    overrides_.emplace_back(info, isSwitch ? value.attached().value_or("yes") : value.required());
    return true;
}

void CommandLine::readTarget(const std::string& argument) {
    if (!connection_.address.empty()) throw OptionError("Give only one computer.");
    if (const SavedConnection* saved = computers_ ? computers_->find(argument) : nullptr) {
        connection_ = *saved;
        return;
    }
    if (!isConnectionFile(argument)) {
        connection_.address = argument;
        connection_.recording = isRecording(argument);
        return;
    }
    connection_ = openConnectionFile(argument, connection_.options);
    if (connection_.address.empty()) throw OptionError("The file " + argument + " has no address.");
}

std::string CommandLine::helpLine(std::string_view name, std::string_view value,
                                  std::string_view help) {
    constexpr std::size_t kColumn = 26;
    std::string line = "  --";
    line.append(name).append(value);
    line.resize(std::max(line.size() + 2, kColumn), ' ');
    return line.append(help).append("\n");
}

std::string CommandLine::optionHelp() {
    std::string text = helpLine("wake", "", "Start the computer over the network first");
    for (const OptionInfo& info : optionTable()) {
        const bool isSwitch = std::holds_alternative<bool ViewerOptions::*>(info.member);
        text += helpLine(info.name, isSwitch ? "[=yes|no]" : " VALUE", info.help);
    }
    return text;
}

}  // namespace solidvnc::viewer
