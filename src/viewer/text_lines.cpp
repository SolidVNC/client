// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/text_lines.h"

#include <algorithm>
#include <cstdio>

#include "solidvnc/record/recording_file.h"
#include "viewer/unicode.h"

namespace solidvnc::viewer {

std::string printableLines(std::string_view text, std::string_view separator) {
    std::string result;
    for (std::string_view rest = trim(text); !rest.empty();) {
        const std::size_t end = std::min(rest.find_first_of("\r\n"), rest.size());
        result += printable(rest.substr(0, end));
        rest.remove_prefix(end);
        rest.remove_prefix(rest.starts_with("\r\n") ? 2 : std::min<std::size_t>(1, rest.size()));
        if (!rest.empty()) result += separator;
    }
    return result;
}

std::string timeText(std::uint32_t milliseconds) {
    const unsigned seconds = milliseconds / 1000;
    const unsigned hours = seconds / 3600;
    const unsigned minutes = seconds / 60 % 60;
    char text[32];
    if (hours > 0) std::snprintf(text, sizeof text, "%u:%02u:%02u", hours, minutes, seconds % 60);
    else std::snprintf(text, sizeof text, "%u:%02u", minutes, seconds % 60);
    return text;
}

std::string recordingName(std::string_view computer, const std::tm& time) {
#ifdef __MSDOS__
    // DOS has only 8 characters. The day, the hour and the minute identify the recording.
    static_cast<void>(computer);
    constexpr const char* kTime = "%d-%H%M";
    std::string name;
#else
    constexpr const char* kTime = " %Y-%m-%d %H.%M";
#ifdef SOLIDVNC_CLASSIC_MAC
    constexpr std::size_t kMaxName = 10;  // The full name has a maximum of 31 characters.
#else
    constexpr std::size_t kMaxName = 60;
#endif
    std::string name(computer.substr(0, kMaxName));
    for (char& c : name) {
        if (static_cast<unsigned char>(c) < ' ' || std::string_view("\\/:*?\"<>|").find(c) != std::string_view::npos) c = '_';
    }
    // A name can end in the middle of a UTF-8 character.
    if (computer.size() > name.size()) {
        while (!name.empty() && (static_cast<unsigned char>(name.back()) & 0xC0) == 0x80) name.pop_back();
        if (!name.empty() && static_cast<unsigned char>(name.back()) >= 0xC0) name.pop_back();
    }
#endif
    char text[32];
    std::strftime(text, sizeof text, kTime, &time);
    return name.append(text).append(record::kFileExtension);
}

}  // namespace solidvnc::viewer
