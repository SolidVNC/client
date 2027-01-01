// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "cli/actions.h"

#include <cstdio>
#include <functional>
#include <optional>

#include "cli/console_viewer.h"
#include "cli/png.h"
#include "solidvnc/base/disk_file.h"
#include "solidvnc/base/files.h"
#include "viewer/keyboard.h"
#include "viewer/unicode.h"

namespace solidvnc::viewer {
namespace {

using std::chrono::milliseconds;

/**
 * Read a number.
 * @param text   The text.
 * @param option  The option name, for the message.
 */
int readNumber(const std::string& text, std::string_view option) {
    int number = 0;
    char rest = 0;
    if (std::sscanf(text.c_str(), "%d%c", &number, &rest) != 1 || number < 0) {
        throw OptionError("The option --" + std::string(option) + " needs a number.");
    }
    return number;
}

/** Writes the picture to a PNG file. */
class ScreenshotAction final : public Action {
public:
    explicit ScreenshotAction(std::string path) : path_(std::move(path)) {}
    void run(ConsoleViewer& viewer) const override {
        viewer.waitForPicture();
        writeFile(path_, viewer.connection().picture().read(encodePng));
    }

private:
    std::string path_;
};

/** Types text. */
class TypeAction final : public Action {
public:
    explicit TypeAction(const std::string& text) : text_(utf8ToWide(text)) {}
    void run(ConsoleViewer& viewer) const override {
        for (std::size_t i = 0; i < text_.size(); ++i) {
            auto character = static_cast<char32_t>(text_[i]);
            if (isHighSurrogate(character) && i + 1 < text_.size()) {
                character = joinSurrogates(character, static_cast<char32_t>(text_[++i]));
            }
            viewer.connection().sendKeys({keysymForCharacter(character)});
        }
    }

private:
    std::wstring text_;
};

/** Pushes a key combination. */
class KeyAction final : public Action {
public:
    explicit KeyAction(const std::string& keys) {
        auto symbols = parseKeys(keys);
        if (!symbols) throw OptionError("The key \"" + keys + "\" is not known.");
        keysyms_ = std::move(*symbols);
    }
    void run(ConsoleViewer& viewer) const override { viewer.connection().sendKeys(keysyms_); }

private:
    std::vector<std::uint32_t> keysyms_;
};

/** Moves the mouse, and optionally pushes a button. */
class PointerAction final : public Action {
public:
    /**
     * Read the position.
     * @param position  The text, for example "100,200".
     * @param button    The PointerButton to push, or 0.
     */
    PointerAction(const std::string& position, std::uint8_t button) : button_(button) {
        char rest = 0;
        if (std::sscanf(position.c_str(), "%d,%d%c", &position_.x, &position_.y, &rest) != 2) {
            throw OptionError("Give the mouse position as X,Y.");
        }
    }
    void run(ConsoleViewer& viewer) const override {
        ViewerConnection& connection = viewer.connection();
        connection.sendPointer(position_, 0);
        if (button_ == 0) return;
        connection.sendPointer(position_, button_);
        connection.sendPointer(position_, 0);
    }

private:
    Point position_;
    std::uint8_t button_;
};

/** Sends clipboard text. */
class ClipboardAction final : public Action {
public:
    explicit ClipboardAction(std::string text) : text_(std::move(text)) {}
    void run(ConsoleViewer& viewer) const override { viewer.connection().sendClipboard(text_); }

private:
    std::string text_;
};

/** Sends a chat message. */
class ChatAction final : public Action {
public:
    explicit ChatAction(std::string text) : text_(std::move(text)) {}
    void run(ConsoleViewer& viewer) const override { viewer.sendChat(text_); }

private:
    std::string text_;
};

/** Sends a file or a folder. */
class FileAction final : public Action {
public:
    explicit FileAction(std::string path) : path_(std::move(path)) {}
    void run(ConsoleViewer& viewer) const override { viewer.sendFiles(path_); }

private:
    std::string path_;
};

/** Waits for a time. */
class WaitAction final : public Action {
public:
    explicit WaitAction(milliseconds time) : time_(time) {}
    void run(ConsoleViewer& viewer) const override { viewer.wait(time_); }

private:
    milliseconds time_;
};

/** Stays connected and shows the events until the connection ends. */
class WatchAction final : public Action {
public:
    void run(ConsoleViewer& viewer) const override { viewer.wait(std::nullopt); }
};

/** An option of the command line that makes an action. */
struct ActionInfo {
    const char* name;
    const char* value;  ///< The name of the value in the help text, or null.
    const char* help;
    std::function<std::unique_ptr<Action>(const std::string&)> make;
};

/** Get all of the action options. */
const std::vector<ActionInfo>& actionTable() {
    static const std::vector<ActionInfo> table{
        {"screenshot", "FILE", "Write the screen to a PNG file",
         [](const std::string& v) { return std::make_unique<ScreenshotAction>(v); }},
        {"type", "TEXT", "Type text",
         [](const std::string& v) { return std::make_unique<TypeAction>(v); }},
        {"key", "KEYS", "Push a key or a combination, for example ctrl+alt+del",
         [](const std::string& v) { return std::make_unique<KeyAction>(v); }},
        {"move", "X,Y", "Move the mouse",
         [](const std::string& v) { return std::make_unique<PointerAction>(v, 0); }},
        {"click", "X,Y", "Click the left button",
         [](const std::string& v) { return std::make_unique<PointerAction>(v, kLeftButton); }},
        {"right-click", "X,Y", "Click the right button",
         [](const std::string& v) { return std::make_unique<PointerAction>(v, kRightButton); }},
        {"send-clipboard", "TEXT", "Send clipboard text",
         [](const std::string& v) { return std::make_unique<ClipboardAction>(v); }},
        {"send-chat", "TEXT", "Send a message to the person at a SolidVNC server",
         [](const std::string& v) { return std::make_unique<ChatAction>(v); }},
        {"send-file", "PATH", "Send a file or a folder to a SolidVNC server",
         [](const std::string& v) { return std::make_unique<FileAction>(v); }},
        {"wait", "MS", "Wait for this number of milliseconds",
         [](const std::string& v) {
             return std::make_unique<WaitAction>(milliseconds(readNumber(v, "wait")));
         }},
        {"watch", nullptr, "Show the events until you push Ctrl+C",
         [](const std::string&) { return std::make_unique<WatchAction>(); }},
    };
    return table;
}

}  // namespace

bool ConsoleCommandLine::readOption(std::string_view name, Value& value) {
    if (name == "accept-new") return acceptNew_ = true;
    if (name == "gateway") {
        gateway_ = value.required();
        return true;
    }
    if (name == "save-files" || name == "policy-files") {
        std::string& directory = name == "save-files" ? saveFiles_ : policyFiles_;
        directory = value.required();
        if (diskEntry(directory, true).type != DiskEntryType::Directory) {
            throw OptionError("There is no directory " + directory);
        }
        return true;
    }
    if (name == "timeout") {
        timeout_ = std::chrono::seconds(readNumber(value.required(), name));
        return true;
    }
    for (const ActionInfo& info : actionTable()) {
        if (name != info.name) continue;
        actions_.push_back(info.make(info.value == nullptr ? "" : value.required()));
        return true;
    }
    return CommandLine::readOption(name, value);
}

GatewaySettings ConsoleCommandLine::gateway(const GatewaySettings& saved) const {
    GatewaySettings result = gateway_.empty() || gateway_ == saved.address ? saved : GatewaySettings{gateway_};
    // Other users of the computer can see the command line. Thus the key is not an option.
    const std::string key = environment("SOLIDVNC_GATEWAY_KEY");
    if (!key.empty()) result.accessKey = key;
    return result;
}

std::string ConsoleCommandLine::actionHelp() {
    std::string text;
    for (const ActionInfo& info : actionTable()) {
        text += helpLine(info.name, info.value == nullptr ? "" : " " + std::string(info.value), info.help);
    }
    return text;
}

}  // namespace solidvnc::viewer
