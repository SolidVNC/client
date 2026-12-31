// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/keyboard.h"

#include <algorithm>
#include <array>
#include <string>

#include "viewer/unicode.h"

namespace solidvnc::viewer {
namespace {

/** A key without a character. */
struct SpecialKey {
    unsigned virtualKey;
    std::uint32_t normal;    ///< The symbol when the extended bit is off.
    std::uint32_t extended;  ///< The symbol when the extended bit is on.
};

// The VK_ numbers are here, because this file is for all systems. The keys
// of the number pad have the same numbers as the middle keys, but without
// the extended bit.
constexpr SpecialKey kSpecialKeys[] = {
    {0x08, 0xFF08, 0xFF08},  // Backspace
    {0x09, 0xFF09, 0xFF09},  // Tab
    {0x0C, 0xFF9D, 0xFF0B},  // Clear
    {0x0D, 0xFF0D, 0xFF8D},  // Return, number pad Enter
    {0x13, 0xFF13, 0xFF13},  // Pause
    {0x14, 0xFFE5, 0xFFE5},  // Caps Lock
    {0x1B, 0xFF1B, 0xFF1B},  // Escape
    {0x21, 0xFF9A, 0xFF55},  // Page Up
    {0x22, 0xFF9B, 0xFF56},  // Page Down
    {0x23, 0xFF9C, 0xFF57},  // End
    {0x24, 0xFF95, 0xFF50},  // Home
    {0x25, 0xFF96, 0xFF51},  // Left
    {0x26, 0xFF97, 0xFF52},  // Up
    {0x27, 0xFF98, 0xFF53},  // Right
    {0x28, 0xFF99, 0xFF54},  // Down
    {0x2C, 0xFF61, 0xFF61},  // Print Screen
    {0x2D, 0xFF9E, 0xFF63},  // Insert
    {0x2E, 0xFF9F, 0xFFFF},  // Delete
    {0x5B, 0xFFEB, 0xFFEB},  // Left Windows key
    {0x5C, 0xFFEC, 0xFFEC},  // Right Windows key
    {0x5D, 0xFF67, 0xFF67},  // Menu
    {0x6A, 0xFFAA, 0xFFAA},  // Number pad *
    {0x6B, 0xFFAB, 0xFFAB},  // Number pad +
    {0x6C, 0xFFAC, 0xFFAC},  // Number pad separator
    {0x6D, 0xFFAD, 0xFFAD},  // Number pad -
    {0x6E, 0xFFAE, 0xFFAE},  // Number pad decimal point
    {0x6F, 0xFFAF, 0xFFAF},  // Number pad /
    {0x90, 0xFF7F, 0xFF7F},  // Num Lock
    {0x91, 0xFF14, 0xFF14},  // Scroll Lock
    {0xA0, 0xFFE1, 0xFFE1},  // Left Shift
    {0xA1, 0xFFE2, 0xFFE2},  // Right Shift
    {0xA2, 0xFFE3, 0xFFE3},  // Left Ctrl
    {0xA3, 0xFFE4, 0xFFE4},  // Right Ctrl
    {0xA4, 0xFFE9, 0xFFE9},  // Left Alt
    {0xA5, 0xFFEA, 0xFFEA},  // Right Alt
};

/**
 * Get the exact number of a Shift, Ctrl or Alt key. Windows gives the same
 * number for the left key and the right key.
 * @param key  The key message.
 */
unsigned exactKey(const KeyMessage& key) {
    constexpr unsigned kRightShiftScan = 0x36;
    switch (key.virtualKey) {
        case 0x10: return key.scanCode == kRightShiftScan ? 0xA1 : 0xA0;
        case 0x11: return key.extended ? 0xA3 : 0xA2;
        case 0x12: return key.extended ? 0xA5 : 0xA4;
        default: return key.virtualKey;
    }
}

/**
 * Get the identity of a key, to find it again when the user releases it.
 * @param key  The key message.
 */
unsigned keyId(const KeyMessage& key) { return exactKey(key) | (key.extended ? 0x100U : 0U); }

/**
 * Get the symbol of a key that has no character.
 * @param key  The key message.
 * @return The symbol, or 0 if the key has a character.
 */
std::uint32_t specialKeysym(const KeyMessage& key) {
    const unsigned number = exactKey(key);
    if (number >= 0x60 && number <= 0x69) return 0xFFB0 + (number - 0x60);  // Number pad 0 to 9
    if (number >= 0x70 && number <= 0x87) return 0xFFBE + (number - 0x70);  // F1 to F24
    for (const SpecialKey& entry : kSpecialKeys) {
        if (entry.virtualKey == number) return key.extended ? entry.extended : entry.normal;
    }
    return 0;
}

/** A key name for parseKeys(). */
struct KeyName {
    std::string_view name;
    std::uint32_t symbol;
};

constexpr KeyName kKeyNames[] = {
    {"ctrl", keysym::kControlLeft}, {"control", keysym::kControlLeft},
    {"alt", keysym::kAltLeft},      {"shift", keysym::kShiftLeft},
    {"win", 0xFFEB},                {"super", 0xFFEB},
    {"cmd", 0xFFEB},                {"enter", keysym::kReturn},
    {"return", keysym::kReturn},    {"tab", 0xFF09},
    {"esc", 0xFF1B},                {"escape", 0xFF1B},
    {"space", 0x20},                {"plus", '+'},
    {"backspace", 0xFF08},          {"del", keysym::kDelete},
    {"delete", keysym::kDelete},    {"insert", 0xFF63},
    {"home", 0xFF50},               {"end", 0xFF57},
    {"pageup", 0xFF55},             {"pagedown", 0xFF56},
    {"left", 0xFF51},               {"up", 0xFF52},
    {"right", 0xFF53},              {"down", 0xFF54},
    {"menu", 0xFF67},               {"print", 0xFF61},
    {"pause", 0xFF13},
};

/**
 * Get the symbol of one key name.
 * @param name  The name.
 * @return The symbol, or 0 if the name is not known.
 */
std::uint32_t keysymForName(std::string_view name) {
    const std::wstring wide = utf8ToWide(name);
    if (wide.size() == 1) return keysymForCharacter(static_cast<char32_t>(wide[0]));
    std::string lower(name);
    for (char& c : lower) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    }
    for (const KeyName& entry : kKeyNames) {
        if (entry.name == lower) return entry.symbol;
    }
    if (lower.size() < 2 || lower.size() > 3 || lower[0] != 'f') return 0;
    int number = 0;
    for (const char c : lower.substr(1)) {
        if (c < '0' || c > '9') return 0;
        number = number * 10 + (c - '0');
    }
    return number >= 1 && number <= 24 ? 0xFFBE + static_cast<std::uint32_t>(number - 1) : 0;
}

}  // namespace

std::uint32_t keysymForCharacter(char32_t character) {
    if (character == '\n' || character == '\r') return keysym::kReturn;
    if (character < 0x20) return 0xFF00 | character;  // Backspace, Tab and Escape
    // Latin-1 characters are their own symbols. The other characters have an offset.
    return character < 0x100 ? character : 0x01000000 | character;
}

std::optional<std::vector<std::uint32_t>> parseKeys(std::string_view text) {
    std::vector<std::uint32_t> symbols;
    while (true) {
        const std::size_t end = std::min(text.find('+'), text.size());
        const std::uint32_t symbol = keysymForName(text.substr(0, end));
        if (symbol == 0) return std::nullopt;
        symbols.push_back(symbol);
        if (end == text.size()) return symbols;
        text.remove_prefix(end + 1);
    }
}

void KeyTranslator::keyDown(const KeyMessage& key, const KeyText& text) {
    const unsigned id = keyId(key);
    std::uint32_t symbol = specialKeysym(key);
    if (symbol == 0) {
        if (text.deadKey) return;
        // Ctrl changes a letter to a control character. The server does that
        // by itself, thus it must get the letter.
        const bool control = text.typed < 0x20 || text.typed == 0x7F;
        const char32_t character = control ? text.plain : text.typed;
        if (character == 0) return;
        symbol = keysymForCharacter(character);
        // AltGr is Ctrl and Alt together. It made this character, thus the
        // server must not see it as a shortcut.
        if (!control && isDown(keysym::kControlLeft) && isDown(keysym::kAltRight)) {
            sendWithoutModifiers(symbol);
            return;
        }
    }
    // A repeated key keeps its symbol.
    symbol = down_.try_emplace(id, symbol).first->second;
    send_(symbol, true);
}

void KeyTranslator::keyUp(const KeyMessage& key) {
    const auto found = down_.find(keyId(key));
    if (found == down_.end()) return;
    send_(found->second, false);
    down_.erase(found);
}

void KeyTranslator::typeCharacter(char32_t character) {
    const std::uint32_t symbol = keysymForCharacter(character);
    send_(symbol, true);
    send_(symbol, false);
}

void KeyTranslator::releaseAll() {
    for (const auto& [id, symbol] : down_) send_(symbol, false);
    down_.clear();
}

void KeyTranslator::sendWithoutModifiers(std::uint32_t symbol) {
    constexpr std::array kModifiers{keysym::kControlLeft, keysym::kAltRight};
    for (const std::uint32_t modifier : kModifiers) send_(modifier, false);
    send_(symbol, true);
    send_(symbol, false);
    for (const std::uint32_t modifier : kModifiers) send_(modifier, true);
}

bool KeyTranslator::isDown(std::uint32_t symbol) const {
    return std::any_of(down_.begin(), down_.end(),
                       [symbol](const auto& entry) { return entry.second == symbol; });
}

}  // namespace solidvnc::viewer
