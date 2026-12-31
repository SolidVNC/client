// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace solidvnc::viewer {

/** The X11 key symbols that the viewer uses by name. */
namespace keysym {
inline constexpr std::uint32_t kReturn = 0xFF0D;
inline constexpr std::uint32_t kF8 = 0xFFC5;
inline constexpr std::uint32_t kShiftLeft = 0xFFE1;
inline constexpr std::uint32_t kControlLeft = 0xFFE3;
inline constexpr std::uint32_t kControlRight = 0xFFE4;
inline constexpr std::uint32_t kAltLeft = 0xFFE9;
inline constexpr std::uint32_t kAltRight = 0xFFEA;
inline constexpr std::uint32_t kDelete = 0xFFFF;
}  // namespace keysym

/**
 * Get the key symbol of a character.
 * @param character  The Unicode character. A line feed is the Return key.
 */
std::uint32_t keysymForCharacter(char32_t character);

/**
 * Read a key combination, for example "ctrl+alt+del" or "F5".
 * @param text  The key names with a + character between them.
 * @return The key symbols, or nothing if a name is not known.
 */
std::optional<std::vector<std::uint32_t>> parseKeys(std::string_view text);

/** One Windows key message. */
struct KeyMessage {
    unsigned virtualKey = 0;  ///< The VK_ number.
    unsigned scanCode = 0;    ///< Bits 16 to 23 of the message data.
    bool extended = false;    ///< Bit 24 of the message data.
};

/** The text that a key makes. */
struct KeyText {
    char32_t typed = 0;    ///< The character from the keyboard layout, or 0.
    char32_t plain = 0;    ///< The character on the key without Ctrl and Alt, or 0.
    bool deadKey = false;  ///< The key changes the character of the next key.
};

/**
 * Changes Windows key messages to X11 key symbols.
 *
 * The server must get the same symbol when the user pushes and releases a
 * key, also if the Shift key changed between the two. Thus the class keeps
 * the symbol of each key that is down.
 */
class KeyTranslator {
public:
    /** Sends one key. The parameters are the symbol, and true if the key goes down. */
    using Send = std::function<void(std::uint32_t, bool)>;

    /**
     * Make a translator.
     * @param send  Receives the keys.
     */
    explicit KeyTranslator(Send send) : send_(std::move(send)) {}

    /**
     * The user pushed a key, or the key repeats.
     * @param key   The key message.
     * @param text  The text that the key makes.
     */
    void keyDown(const KeyMessage& key, const KeyText& text);

    /**
     * The user released a key.
     * @param key  The key message.
     */
    void keyUp(const KeyMessage& key);

    /**
     * Send a character that has no key, for example from an input method.
     * @param character  The character.
     */
    void typeCharacter(char32_t character);

    /** Release all keys. Use this function when the window loses the keyboard. */
    void releaseAll();

private:
    /**
     * Send a character, and hide the keys that select it from the server.
     * @param symbol  The key symbol of the character.
     */
    void sendWithoutModifiers(std::uint32_t symbol);

    /**
     * Tell if one of the keys that are down has a symbol.
     * @param symbol  The key symbol.
     */
    bool isDown(std::uint32_t symbol) const;

    Send send_;
    std::map<unsigned, std::uint32_t> down_;  ///< The symbol of each key that is down.
};

}  // namespace solidvnc::viewer
