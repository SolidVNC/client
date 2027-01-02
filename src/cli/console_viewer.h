// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>

#include "viewer/viewer_connection.h"

namespace solidvnc::viewer {

/** A viewer without a window. It writes the events to the console. */
class ConsoleViewer {
public:
    /**
     * Start to connect.
     * @param target   The computer and the settings.
     * @param trust    The known servers.
     * @param timeout  The maximum time to wait for the server.
     * @param acceptNew  True to accept a new server without a question.
     * @param saveFiles  The directory for files from the other computer. With
     *     an empty text, the program refuses them.
     * @param gateway    Finds a computer with a code.
     */
    ConsoleViewer(const SavedConnection& target, ServerTrust trust, std::chrono::milliseconds timeout,
                  bool acceptNew, const std::string& saveFiles, GatewaySettings gateway = {});

    /** Get the connection. */
    ViewerConnection& connection() noexcept { return connection_; }

    /**
     * Wait until the other computer answers, without the time limit of the other functions.
     * @throws Error  The computer did not start.
     */
    void waitForStart();

    /**
     * Wait until the picture is there and does not change.
     *
     * A screen with a video always changes. Thus the function accepts such
     * a picture at the end of the time limit.
     * @throws Error  The connection ended, or there is no picture.
     */
    void waitForPicture();

    /**
     * Wait, and show the events.
     * @param time  The time, or nothing to wait until the connection ends.
     * @throws Error  The connection ended with a failure.
     */
    void wait(std::optional<std::chrono::milliseconds> time);

    /**
     * Send a chat message. The function waits until the other computer permits chat.
     * @param text  The UTF-8 text.
     * @throws Error  The connection ended, or there is no chat.
     */
    void sendChat(const std::string& text);

    /**
     * Send a file or a folder. The function waits until the other computer has it.
     * @param path  The UTF-8 path.
     * @throws Error  The connection ended, or the other computer did not get all files.
     */
    void sendFiles(const std::string& path);

    /** Send the last input and end the connection. */
    void close();

private:
    using Clock = std::chrono::steady_clock;

    /**
     * Wait for new events or a new picture, and use them.
     * @param end  The latest time to return.
     * @return False if nothing occurred until then.
     */
    bool process(Clock::time_point end);

    // One function for each event that is important here.
    void handle(const event::Connected&);
    void handle(const event::SecurityKnown& event);
    void handle(const event::IdentityKnown& event);
    void handle(const event::TrustNeeded& event);
    void handle(const event::CredentialsNeeded& event);
    void handle(const event::BrowserNeeded& event);
    void handle(const event::BrowserDone&) {}
    void handle(const event::QuestionsNeeded& event);
    void handle(const event::NameChanged& event);
    void handle(const event::SizeChanged& event);
    void handle(const event::CursorChanged&) {}
    void handle(const event::ClipboardChanged& event);
    void handle(const event::ChatChanged& event);
    void handle(const event::ChatReceived& event);
    void handle(const event::ChatSent& event);
    void handle(const event::FilesChanged& event);
    void handle(const event::TransfersChanged&);
    void handle(const event::RecordingChanged&) {}  // This program does not record.
    void handle(const event::Printed& event);
    void handle(const event::OtherRecording& event);
    void handle(const event::Bell&);
    void handle(const event::Waking&);
    void handle(const event::Ended& event);

    /**
     * Offer the account services of the server to the user.
     * @param request      The methods of the server.
     * @param hasPassword  True if the environment has a password.
     * @return True if the function gave an answer, or false to use a password.
     */
    bool useAccountService(const CredentialRequest& request, bool hasPassword);

    std::mutex mutex_;
    std::condition_variable changed_;
    bool woken_ = false;

    std::chrono::milliseconds timeout_;
    bool acceptNew_;
    bool saveFiles_;  ///< Accept all files from the other computer.
    bool answered_ = false;  ///< The other computer started the sign-in.
    bool hasPicture_ = false;
    bool chat_ = false;     ///< The other computer permits chat.
    bool canSend_ = false;  ///< The other computer accepts files.
    std::vector<FileTransfer> transfers_;
    std::optional<SessionResult> result_;
    ViewerConnection connection_;  ///< The last member, because its threads use the others.
};

}  // namespace solidvnc::viewer
