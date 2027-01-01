// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/chat_log.h"

#include <utility>

#include "viewer/text_lines.h"
#include "viewer/unicode.h"

namespace solidvnc::viewer {
namespace {

constexpr std::string_view kLineEnd = "\r\n";
/** Moves each line after the first one to the right. */
constexpr std::string_view kNextLine = "\r\n    ";

}  // namespace

void ChatLog::add(std::string_view time, std::string_view who, std::string_view text) {
    std::string message = "[" + std::string(time) + "] ";
    message += printable(trim(who.substr(0, who.find_first_of("\r\n")))) + ": ";
    message += printableLines(text, kNextLine);
    message += kLineEnd;
    length_ += message.size();
    messages_.push_back(std::move(message));
    while (length_ > kMaxLength && messages_.size() > 1) {
        length_ -= messages_.front().size();
        messages_.pop_front();
    }
}

std::string ChatLog::text() const {
    std::string all;
    all.reserve(length_);
    for (const std::string& message : messages_) all += message;
    return all;
}

}  // namespace solidvnc::viewer
