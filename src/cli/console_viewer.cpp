// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "cli/console_viewer.h"

#include <algorithm>
#include <cstdio>

#include "cli/console.h"
#include "solidvnc/base/files.h"
#include "viewer/unicode.h"

namespace solidvnc::viewer {

ConsoleViewer::ConsoleViewer(const SavedConnection& target, std::chrono::milliseconds timeout,
                             bool acceptNew)
    : timeout_(timeout), acceptNew_(acceptNew), connection_(target, ServerTrust(knownServersPath()), [this] {
          const std::scoped_lock lock(mutex_);
          woken_ = true;
          changed_.notify_all();
      }) {}

bool ConsoleViewer::process(Clock::time_point end) {
    {
        std::unique_lock lock(mutex_);
        const auto ready = [this] { return woken_; };
        // Some systems cannot wait until the maximum time point.
        if (end == Clock::time_point::max()) changed_.wait(lock, ready);
        else if (!changed_.wait_until(lock, end, ready)) return false;
        woken_ = false;
    }
    for (const Event& item : connection_.takeEvents()) {
        std::visit([this](const auto& event) { handle(event); }, item);
    }
    if (!connection_.picture().takeDamage().empty()) hasPicture_ = true;
    if (result_ && result_->reason != EndReason::Stopped) {
        throw Error(result_->reason, printable(result_->message));
    }
    return true;
}

void ConsoleViewer::waitForPicture() {
    constexpr std::chrono::milliseconds kQuiet(500);
    const auto end = Clock::now() + timeout_;
    while (!hasPicture_) {
        if (!process(end)) throw NetworkError("The server sent no picture.");
    }
    while (Clock::now() < end && process(std::min(end, Clock::now() + kQuiet))) {
    }
}

void ConsoleViewer::sendChat(const std::string& text) {
    const auto end = Clock::now() + timeout_;
    while (!chat_) {
        if (!process(end)) throw UnsupportedError("The other computer does not permit chat.");
    }
    connection_.sendChat(text);
}

void ConsoleViewer::wait(std::optional<std::chrono::milliseconds> time) {
    const auto end = time ? Clock::now() + *time : Clock::time_point::max();
    while (!result_ && process(end)) {
    }
}

void ConsoleViewer::close() {
    connection_.flush();
    connection_.stop();
    while (!result_) process(Clock::time_point::max());
}

void ConsoleViewer::handle(const event::Connected&) { std::puts("Connected."); }

void ConsoleViewer::handle(const event::SecurityKnown& event) {
    const SecurityInfo& security = event.security;
    if (security.encryptionBits > 0) {
        std::printf("Security: %s, %d-bit encryption\n", security.name.c_str(), security.encryptionBits);
    } else {
        std::printf("Security: %s. The connection is not encrypted.\n", security.name.c_str());
    }
}

void ConsoleViewer::handle(const event::IdentityKnown& event) {
    std::printf("Catchphrase: %s\nFingerprint: %s\n", event.identity.catchphrase.c_str(),
                event.identity.fingerprint.c_str());
}

void ConsoleViewer::handle(const event::TrustNeeded& event) {
    if (acceptNew_ && event.question == TrustQuestion::New) {
        connection_.answerTrust(true);
        return;
    }
    std::fprintf(stderr, "%s\n", trustText(event.question));
    if (consoleIsInteractive()) {
        connection_.answerTrust(askConsole("Type yes to continue: ", false) == "yes");
        return;
    }
    if (event.question == TrustQuestion::New) {
        std::fputs("To accept a new computer without a question, use --accept-new.\n", stderr);
    }
    connection_.answerTrust(false);
}

void ConsoleViewer::handle(const event::CredentialsNeeded& event) {
    Credentials credentials{environment("VNC_USERNAME"), environment("VNC_PASSWORD")};
    const bool needsName = event.request.needsUserName && credentials.userName.empty();
    if (needsName || credentials.password.empty()) {
        if (!consoleIsInteractive()) {
            std::fputs(event.request.needsUserName
                           ? "The server needs a user name and a password. Set VNC_USERNAME and VNC_PASSWORD.\n"
                           : "The server needs a password. Set VNC_PASSWORD.\n", stderr);
            connection_.answerCredentials(std::nullopt);
            return;
        }
        if (needsName) credentials.userName = askConsole("User name: ", false);
        if (credentials.password.empty()) credentials.password = askConsole("Password: ", true);
    }
    connection_.answerCredentials(std::move(credentials));
}

void ConsoleViewer::handle(const event::NameChanged& event) {
    std::printf("Computer: %s\n", printable(event.name).c_str());
}

void ConsoleViewer::handle(const event::SizeChanged& event) {
    std::printf("Screen: %d x %d\n", event.size.width, event.size.height);
}

void ConsoleViewer::handle(const event::ClipboardChanged& event) {
    std::printf("Clipboard: %s\n", printable(event.text).c_str());
}

void ConsoleViewer::handle(const event::ChatChanged& event) { chat_ = event.available; }

void ConsoleViewer::handle(const event::ChatReceived& event) {
    const std::string sender = event.sender.empty() ? "" : " from " + printable(event.sender);
    std::printf("Message%s: %s\n", sender.c_str(), printable(event.text).c_str());
}

void ConsoleViewer::handle(const event::ChatSent& event) {
    if (!event.sent) std::fputs("The other computer did not get the message.\n", stderr);
}

void ConsoleViewer::handle(const event::Bell&) { std::puts("Bell"); }

void ConsoleViewer::handle(const event::Ended& event) { result_ = event.result; }

}  // namespace solidvnc::viewer
