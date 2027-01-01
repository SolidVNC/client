// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <cstddef>
#include <deque>
#include <string>
#include <string_view>

namespace solidvnc::viewer {

/** The text of a conversation. It forgets the oldest messages when it becomes too long. */
class ChatLog {
public:
    /** The maximum length in bytes. The text field of Windows 95 can show this. */
    static constexpr std::size_t kMaxLength = 30000;

    /**
     * Add a message. The other computer cannot change how the messages look:
     * control characters become question marks, and each line after the first
     * one starts with spaces.
     * @param time  The time, for example "14:05".
     * @param who   The person who wrote the message. Only the first line is used.
     * @param text  The UTF-8 text.
     */
    void add(std::string_view time, std::string_view who, std::string_view text);

    /** Get all messages. The lines end with a carriage return and a line feed. */
    std::string text() const;

private:
    std::deque<std::string> messages_;
    std::size_t length_ = 0;
};

}  // namespace solidvnc::viewer
