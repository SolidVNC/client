// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

#include "viewer/keyboard.h"

using namespace solidvnc::viewer;

namespace {

using Sent = std::vector<std::pair<std::uint32_t, bool>>;

constexpr KeyMessage kShift{0x10, 0x2A, false};
constexpr KeyMessage kControl{0x11, 0x1D, false};
constexpr KeyMessage kAltGr{0x12, 0x38, true};
constexpr KeyMessage kA{'A', 0x1E, false};

/** A translator that keeps the keys that it sends. */
struct Keyboard {
    Sent sent;
    KeyTranslator translator{[this](std::uint32_t symbol, bool down) { sent.emplace_back(symbol, down); }};
};

}  // namespace

TEST_CASE("Characters have the X11 key symbols") {
    CHECK(keysymForCharacter('a') == 'a');
    CHECK(keysymForCharacter(0xE9) == 0xE9);
    CHECK(keysymForCharacter(0x20AC) == 0x010020AC);
    CHECK(keysymForCharacter('\n') == keysym::kReturn);
    CHECK(keysymForCharacter('\t') == 0xFF09);
}

TEST_CASE("parseKeys reads key combinations") {
    CHECK(parseKeys("ctrl+alt+del") ==
          std::vector{keysym::kControlLeft, keysym::kAltLeft, keysym::kDelete});
    CHECK(parseKeys("F8") == std::vector{keysym::kF8});
    CHECK(parseKeys("Shift+a") == std::vector<std::uint32_t>{keysym::kShiftLeft, 'a'});
    for (const char* wrong : {"", "f0", "f25", "ctrl+", "f1x", "hyper"}) {
        CAPTURE(wrong);
        CHECK_FALSE(parseKeys(wrong));
    }
}

TEST_CASE("A key gives the same symbol when it goes up") {
    Keyboard keyboard;
    keyboard.translator.keyDown(kShift, {});
    keyboard.translator.keyDown(kA, {'A', 'A'});
    keyboard.translator.keyUp(kShift);
    keyboard.translator.keyDown(kA, {'a', 'a'});  // The key repeats without Shift.
    keyboard.translator.keyUp(kA);
    CHECK(keyboard.sent == Sent{{keysym::kShiftLeft, true}, {'A', true}, {keysym::kShiftLeft, false},
                                {'A', true}, {'A', false}});
}

TEST_CASE("Ctrl with a letter sends the letter") {
    Keyboard keyboard;
    keyboard.translator.keyDown(kControl, {});
    keyboard.translator.keyDown(kA, {1, 'a'});
    CHECK(keyboard.sent == Sent{{keysym::kControlLeft, true}, {'a', true}});
}

TEST_CASE("AltGr is not a shortcut") {
    Keyboard keyboard;
    keyboard.translator.keyDown(kControl, {});
    keyboard.translator.keyDown(kAltGr, {});
    keyboard.sent.clear();
    keyboard.translator.keyDown({'Q', 0x10, false}, {'@', 'q'});
    CHECK(keyboard.sent == Sent{{keysym::kControlLeft, false}, {keysym::kAltRight, false}, {'@', true},
                                {'@', false}, {keysym::kControlLeft, true}, {keysym::kAltRight, true}});
}

TEST_CASE("The number pad and the middle keys are different") {
    Keyboard keyboard;
    keyboard.translator.keyDown({0x24, 0x47, true}, {});   // Home
    keyboard.translator.keyDown({0x24, 0x47, false}, {});  // Number pad 7 without Num Lock
    keyboard.translator.keyDown({0x67, 0x47, false}, {'7', '7'});
    keyboard.translator.keyDown({0x0D, 0x1C, true}, {'\r', '\r'});
    CHECK(keyboard.sent == Sent{{0xFF50, true}, {0xFF95, true}, {0xFFB7, true}, {0xFF8D, true}});
}

TEST_CASE("A dead key sends nothing") {
    Keyboard keyboard;
    keyboard.translator.keyDown({0xDE, 0x28, false}, {0, '\'', true});
    keyboard.translator.keyUp({0xDE, 0x28, false});
    CHECK(keyboard.sent.empty());
}

TEST_CASE("releaseAll releases the keys that are down") {
    Keyboard keyboard;
    keyboard.translator.keyDown(kShift, {});
    keyboard.sent.clear();
    keyboard.translator.releaseAll();
    keyboard.translator.releaseAll();
    keyboard.translator.keyUp(kShift);
    CHECK(keyboard.sent == Sent{{keysym::kShiftLeft, false}});
}
