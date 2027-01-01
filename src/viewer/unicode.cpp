// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/unicode.h"

#include <cstdint>

namespace solidvnc::viewer {
namespace {

constexpr char32_t kReplacement = 0xFFFD;

/**
 * Add one character to UTF-8 text.
 * @param out   The text.
 * @param code  The character.
 */
void appendUtf8(std::string& out, char32_t code) {
    const auto put = [&out](char32_t byte) { out.push_back(static_cast<char>(byte)); };
    if (code < 0x80) {
        put(code);
        return;
    }
    if (code < 0x800) {
        put(0xC0 | (code >> 6));
    } else {
        if (code < 0x10000) {
            put(0xE0 | (code >> 12));
        } else {
            put(0xF0 | (code >> 18));
            put(0x80 | ((code >> 12) & 0x3F));
        }
        put(0x80 | ((code >> 6) & 0x3F));
    }
    put(0x80 | (code & 0x3F));
}

/**
 * Read one character from UTF-8 text.
 * @param text      The text.
 * @param position  The start of the character. The function moves it to the next one.
 */
char32_t nextCharacter(std::string_view text, std::size_t& position) {
    const auto byte = [&](std::size_t i) { return static_cast<std::uint8_t>(text[i]); };
    const std::uint8_t first = byte(position++);
    if (first < 0x80) return first;
    const int more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : 1;
    if (first < 0xC2 || first > 0xF4) return kReplacement;
    char32_t code = first & (0x3F >> more);
    for (int i = 0; i < more; ++i) {
        if (position == text.size() || (byte(position) & 0xC0) != 0x80) return kReplacement;
        code = (code << 6) | (byte(position++) & 0x3F);
    }
    // A character must have its shortest form.
    constexpr char32_t kSmallest[] = {0x80, 0x800, 0x10000};
    const bool surrogate = isHighSurrogate(code) || isLowSurrogate(code);
    return code < kSmallest[more - 1] || surrogate || code > 0x10FFFF ? kReplacement : code;
}

/**
 * Change a capital letter to a small letter. The function knows the Latin,
 * Greek and Cyrillic letters of the usual Windows code pages. It does not
 * use the functions of the system, because they depend on the language.
 * @param code  The character.
 */
char32_t smallLetter(char32_t code) {
    const auto between = [code](char32_t first, char32_t last) { return code >= first && code <= last; };
    if (between('A', 'Z')) return code + 0x20;
    if (between(0xC0, 0xDE) && code != 0xD7) return code + 0x20;
    // In these two areas, each capital letter is adjacent to its small letter.
    if (between(0x100, 0x137) && code != 0x130) return code | 1;
    if (between(0x14A, 0x177)) return code | 1;
    if (between(0x139, 0x148) || between(0x179, 0x17E)) return code + (code & 1);
    if (code == 0x178) return 0xFF;
    if (between(0x391, 0x3A9)) return code + 0x20;
    if (between(0x400, 0x40F)) return code + 0x50;
    if (between(0x410, 0x42F)) return code + 0x20;
    return code;
}

}  // namespace

std::string foldCase(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size();) appendUtf8(out, smallLetter(nextCharacter(text, i)));
    return out;
}

std::string printable(std::string_view text) {
    std::wstring wide = utf8ToWide(text);
    for (wchar_t& c : wide) {
        const bool control = c < 0x20 || (c >= 0x7F && c < 0xA0);
        if (control && c != L'\t' && c != L'\n') c = L'?';
    }
    return wideToUtf8(wide);
}

std::string wideToUtf8(std::wstring_view text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        char32_t code = static_cast<char32_t>(text[i]);
        if (isHighSurrogate(code) && i + 1 < text.size() &&
            isLowSurrogate(static_cast<char32_t>(text[i + 1]))) {
            code = joinSurrogates(code, static_cast<char32_t>(text[++i]));
        } else if (isHighSurrogate(code) || isLowSurrogate(code) || code > 0x10FFFF) {
            code = kReplacement;
        }
        appendUtf8(out, code);
    }
    return out;
}

std::wstring utf8ToWide(std::string_view text) {
    std::wstring out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size();) {
        const char32_t code = nextCharacter(text, i);
        if constexpr (sizeof(wchar_t) == 2) {
            if (code >= 0x10000) {
                out.push_back(static_cast<wchar_t>(0xD800 + ((code - 0x10000) >> 10)));
                out.push_back(static_cast<wchar_t>(0xDC00 + (code & 0x3FF)));
                continue;
            }
        }
        out.push_back(static_cast<wchar_t>(code));
    }
    return out;
}

}  // namespace solidvnc::viewer
