// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "cli/console_viewer.h"

#include <algorithm>
#include <cstdio>
#include <utility>

#include "cli/console.h"
#include "solidvnc/base/files.h"
#include "solidvnc/files/local_files.h"
#include "viewer/text_lines.h"
#include "viewer/transfer_list.h"
#include "viewer/unicode.h"
#include "viewer/wake_list.h"

namespace solidvnc::viewer {

ConsoleViewer::ConsoleViewer(const SavedConnection& target, ServerTrust trust,
                             std::chrono::milliseconds timeout, bool acceptNew, const std::string& saveFiles,
                             GatewaySettings gateway)
    : timeout_(timeout), acceptNew_(acceptNew), saveFiles_(!saveFiles.empty()),
      connection_(target, std::move(trust), [this] {
          const std::scoped_lock lock(mutex_);
          woken_ = true;
          changed_.notify_all();
      }, ViewerConnection::kUsualScreen, {.downloads = saveFiles, .gateway = std::move(gateway), .wakeList = wakeListPath()}) {}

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

void ConsoleViewer::waitForStart() {
    // The connection has its own time limit for this.
    while (!answered_ && !result_) process(Clock::time_point::max());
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

void ConsoleViewer::sendFiles(const std::string& path) {
    const auto end = Clock::now() + timeout_;
    while (!canSend_) {
        if (!process(end)) throw UnsupportedError("The other computer does not accept files.");
    }
    std::vector<FileToSend> files = filesToSend(path);
    if (files.empty()) throw Error(EndReason::InternalError, "There is no file to send in " + path);

    const std::ptrdiff_t count = std::ssize(files);
    const TransferNumber last = transfers_.empty() ? 0 : transfers_.back().number;
    const auto countSent = [&](auto condition) {
        return std::ranges::count_if(transfers_, [&](const FileTransfer& item) {
            return item.outgoing && item.number > last && condition(item);
        });
    };
    connection_.sendFiles(std::move(files));
    while (countSent([](const FileTransfer& item) { return !isPending(item); }) < count) {
        process(Clock::time_point::max());
    }
    if (countSent([](const FileTransfer& item) { return item.step == TransferStep::Done; }) < count) {
        throw Error(EndReason::InternalError, "The other computer did not get all files.");
    }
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

void ConsoleViewer::handle(const event::Connected&) {
    answered_ = true;
    std::puts("Connected.");
    if (const auto path = connection_.path()) std::printf("Path: %s\n", pathText(*path));
}

void ConsoleViewer::handle(const event::SecurityKnown& event) {
    answered_ = true;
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
    const bool gateway = !event.gateway.empty();
    if (gateway) {
        std::printf("Gateway: %s\nCatchphrase of the gateway: %s\n", event.gateway.c_str(),
                    event.identity.catchphrase.c_str());
        std::fflush(stdout);
    }
    if (acceptNew_ && event.question == TrustQuestion::New) {
        connection_.answerTrust(true);
        return;
    }
    std::fprintf(stderr, "%s\n", trustText(event.question, gateway).c_str());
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
    if (useAccountService(event.request, !credentials.password.empty())) return;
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

bool ConsoleViewer::useAccountService(const CredentialRequest& request, bool hasPassword) {
    if (request.tokens.empty() || (request.acceptsPassword && (hasPassword || !consoleIsInteractive()))) return false;
    if (!consoleIsInteractive()) {
        std::fputs("The server needs a sign-in on a web page, and nobody can do it.\n", stderr);
        connection_.answerCredentials(std::nullopt);
        return true;
    }
    for (const TokenMethod& service : request.tokens) {
        const std::string prompt = "Type yes to sign in with " + serviceName(service.issuer) + ": ";
        if (askConsole(prompt, false) != "yes") continue;
        connection_.signInWith(service);
        return true;
    }
    if (request.acceptsPassword) return false;
    connection_.answerCredentials(std::nullopt);
    return true;
}

void ConsoleViewer::handle(const event::BrowserNeeded& event) {
    std::printf("Open this address in a web browser on this computer:\n%s\n", event.address.c_str());
    std::fflush(stdout);
}

void ConsoleViewer::handle(const event::QuestionsNeeded& event) {
    const std::string text = printableLines(event.request.text, "\n  ");
    if (!text.empty()) std::printf("The other computer writes:\n  %s\n", text.c_str());
    std::fflush(stdout);
    if (!event.request.questions.empty() && !consoleIsInteractive()) {
        std::fputs("The other computer has a question, and nobody can answer it.\n", stderr);
        connection_.answerQuestions(std::nullopt);
        return;
    }
    std::vector<std::string> answers;
    for (const SignInQuestion& question : event.request.questions) {
        const std::string prompt = "The other computer asks: " + printableLines(question.text, "\n  ") + "\n> ";
        answers.push_back(askConsole(prompt, question.secret));
    }
    connection_.answerQuestions(std::move(answers));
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

void ConsoleViewer::handle(const event::FilesChanged& event) { canSend_ = event.canSend; }

void ConsoleViewer::handle(const event::TransfersChanged&) {
    const std::vector<FileTransfer> before = std::exchange(transfers_, connection_.transfers());
    for (const FileTransfer& item : transfers_) {
        const auto old = std::ranges::find(before, item.number, &FileTransfer::number);
        if (old != before.end() && old->step == item.step) continue;
        if (item.print && item.step == TransferStep::Done) continue;  // The event Printed tells the result.
        const std::string name = printable(item.name);
        if (item.step == TransferStep::Question && saveFiles_) {
            connection_.acceptFile(item.number);
        } else if (item.step == TransferStep::Question) {
            std::fprintf(stderr, "Refused the file %s. To accept files, use --save-files.\n", name.c_str());
            connection_.stopFile(item.number);
        } else if (!isPending(item)) {
            std::printf("File: %s: %s\n", name.c_str(), transferStatus(item).c_str());
        }
    }
}

void ConsoleViewer::handle(const event::Printed& event) {
    if (event.error.empty()) std::printf("Printed: %s\n", event.title.c_str());
    else std::fprintf(stderr, "Not printed: %s: %s\n", event.title.c_str(), event.error.c_str());
}

void ConsoleViewer::handle(const event::OtherRecording& event) {
    std::puts(event.on ? "The other computer records this session." : "The other computer ended its recording.");
}

void ConsoleViewer::handle(const event::Bell&) { std::puts("Bell"); }

void ConsoleViewer::handle(const event::Waking&) {
    std::puts("Starting the computer. This can take two minutes.");
}

void ConsoleViewer::handle(const event::Ended& event) {
    result_ = event.result;
    if (event.canWake) std::fputs("If the computer sleeps, use --wake to start it.\n", stderr);
}

}  // namespace solidvnc::viewer
