// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <string>
#include <string_view>

namespace solidvnc::viewer {

/**
 * Change wide text to UTF-8. The size of wchar_t can be 16 or 32 bits. An
 * incomplete surrogate pair becomes U+FFFD.
 * @param text  The wide text.
 */
std::string wideToUtf8(std::wstring_view text);

/**
 * Change UTF-8 text to wide text. A sequence that is not correct becomes U+FFFD.
 * @param text  The UTF-8 text.
 */
std::wstring utf8ToWide(std::string_view text);

/**
 * Change the capital letters to small letters, to compare two texts.
 * @param text  The UTF-8 text.
 */
std::string foldCase(std::string_view text);

/**
 * Replace the control characters in a text from a different computer. They
 * can operate a terminal, for example change its title.
 * @param text  The UTF-8 text.
 * @return The text with a question mark for each control character. Tabs and
 *     line feeds stay.
 */
std::string printable(std::string_view text);

/**
 * Join the two halves of a UTF-16 surrogate pair.
 * @param high  The first half, 0xD800 to 0xDBFF.
 * @param low   The second half, 0xDC00 to 0xDFFF.
 */
constexpr char32_t joinSurrogates(char32_t high, char32_t low) {
    return 0x10000 + ((high - 0xD800) << 10) + (low - 0xDC00);
}

/** Tell if a value is the first half of a surrogate pair. */
constexpr bool isHighSurrogate(char32_t value) { return value >= 0xD800 && value < 0xDC00; }

/** Tell if a value is the second half of a surrogate pair. */
constexpr bool isLowSurrogate(char32_t value) { return value >= 0xDC00 && value < 0xE000; }

}  // namespace solidvnc::viewer
