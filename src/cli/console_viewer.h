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
     * @param timeout  The maximum time to wait for the server.
     * @param acceptNew  True to accept a new server without a question.
     */
    ConsoleViewer(const SavedConnection& target, std::chrono::milliseconds timeout, bool acceptNew);

    /** Get the connection. */
    ViewerConnection& connection() noexcept { return connection_; }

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
    void handle(const event::NameChanged& event);
    void handle(const event::SizeChanged& event);
    void handle(const event::CursorChanged&) {}
    void handle(const event::ClipboardChanged& event);
    void handle(const event::ChatChanged& event);
    void handle(const event::ChatReceived& event);
    void handle(const event::ChatSent& event);
    void handle(const event::Bell&);
    void handle(const event::Ended& event);

    std::mutex mutex_;
    std::condition_variable changed_;
    bool woken_ = false;

    std::chrono::milliseconds timeout_;
    bool acceptNew_;
    bool hasPicture_ = false;
    bool chat_ = false;  ///< The other computer permits chat.
    std::optional<SessionResult> result_;
    ViewerConnection connection_;  ///< The last member, because its threads use the others.
};

}  // namespace solidvnc::viewer
