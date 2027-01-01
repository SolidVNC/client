// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "solidvnc/base/tcp_listener.h"
#include "solidvnc/rfb/server_session.h"

namespace solidvnc::test {

/**
 * A SolidVNC server on this computer, with encryption and for one client.
 * It asks for no password, and it answers each chat message.
 */
class SolidVncServer final : public rfb::ServerListener {
public:
    /**
     * Start the server.
     * @param size      The size of the screen.
     * @param features  The functions that the client can use.
     */
    SolidVncServer(Size size, Feature features);
    ~SolidVncServer() override;

    /** Get the address for a viewer. */
    std::string address() const { return "127.0.0.1::" + std::to_string(listener_.port()); }

    /**
     * Send a chat message.
     * @param text    The UTF-8 text.
     * @param sender  The name of a different client, or an empty text.
     * @return False if the client cannot get it.
     */
    bool sendChat(const std::string& text, const std::string& sender = {});

    /**
     * Change the functions that the client can use.
     * @param features  The functions.
     */
    void permit(Feature features);

    /** Wait until the client disconnects. */
    void wait();

private:
    rfb::Decision onSignIn(const rfb::SignInAttempt&) override { return rfb::Decision::accept(); }
    void onChat(const std::string& text, const std::string& sender) override;

    /**
     * Wait for the session.
     * @return The session, or null if the server stops.
     */
    rfb::ServerSession* session();

    rfb::ServerScreen screen_;
    Feature features_;
    tls::Credentials credentials_;
    TcpListener listener_;
    std::mutex mutex_;
    std::condition_variable changed_;
    std::unique_ptr<rfb::ServerSession> session_;
    bool ended_ = false;
    std::thread thread_;  ///< The last member, because the thread uses the others.
};

}  // namespace solidvnc::test
