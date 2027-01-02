// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "solidvnc/base/tcp_listener.h"
#include "solidvnc/files/file_exchange.h"
#include "solidvnc/rfb/server_session.h"
#include "solidvnc/video/video_codec.h"

namespace solidvnc::test {

/** How a SolidVncServer examines its clients. */
struct SignInRules {
    /** Examines the data of a client, and can ask questions. Without it, the server needs no data. */
    std::function<rfb::Decision(const rfb::SignInAttempt&)> decide{};
    bool password = false;              ///< Accept a user name and a password.
    std::vector<TokenMethod> tokens{};  ///< The single sign-on methods.
    int connections = 1;                ///< The number of clients, one after the other.
    /** Waits for a client, and gives null at the end. Without it, the clients use TCP. */
    std::function<std::unique_ptr<Stream>()> accept{};
    std::vector<NetworkCard> cards{};          ///< The network cards that the server tells to the clients.
    const video::VideoCodec* video = nullptr;  ///< Sends video to the clients. Null is for no video.
};

/**
 * A SolidVNC server on this computer, with encryption and for one client.
 * It answers each chat message, and accepts all files.
 */
class SolidVncServer final : public FileExchangeEvents<rfb::ServerListener>, private FileExchangeListener {
public:
    /**
     * Start the server.
     * @param size      The size of the screen.
     * @param features  The functions that the client can use.
     * @param directory  The directory for the received files.
     * @param rules     How to examine the client.
     */
    SolidVncServer(Size size, Feature features, std::string directory = ".", SignInRules rules = {});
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

    /**
     * Send a file or a folder, when the client permits it.
     * @param path  The UTF-8 path.
     */
    void sendFiles(const std::string& path);

    /**
     * Print a file at the client, when the client has a printer.
     * @param path  The UTF-8 path.
     * @param job   The settings.
     */
    void print(const std::string& path, PrintJob job);

    /** Wait until the client tells about its printer. The name is empty if this did not occur in 20 seconds. */
    Printer waitForPrinter();

    /**
     * Play sound at the client.
     * @param format   The format.
     * @param samples  The samples.
     * @return False if the client does not get the sound.
     */
    bool sendSound(const SoundFormat& format, std::span<const std::int16_t> samples);

    /**
     * Change the picture to one color.
     * @param color  The color.
     */
    void fill(Pixel color);

    /**
     * Move the center of a picture as a video does, and then show the picture without a change.
     * @param picture  The picture. It has the size of the screen.
     * @param count    The number of frames. There are 30 each second.
     */
    void playVideo(const Framebuffer& picture, int count);

    /**
     * Tell the client that this computer records the session, or ends the recording.
     * @param on  True for the start.
     */
    void announceRecording(bool on);

    /**
     * Wait until the client tells about its recording.
     * @param on  True to wait for the start, or false for the end.
     * @return False if this did not occur in 20 seconds.
     */
    bool waitForRecording(bool on);

    /** Wait until the client disconnects. */
    void wait();

private:
    void onTransfersChanged() override {}
    void onRecordingChanged(bool on) override;
    void onPrinterChanged(const Printer& printer) override;
    rfb::Decision onSignIn(const rfb::SignInAttempt& attempt) override {
        return rules_.decide ? rules_.decide(attempt) : rfb::Decision::accept();
    }
    void onChat(const std::string& text, const std::string& sender) override;

    /**
     * Operate the session of one client.
     * @param stream  The connection.
     */
    void serve(std::unique_ptr<Stream> stream);

    /**
     * Wait for the session.
     * @return The session, or null if the server stops.
     */
    rfb::ServerSession* session();

    rfb::ServerScreen screen_;
    Feature features_;
    const SignInRules rules_;
    tls::Credentials credentials_;
    TcpListener listener_;
    std::mutex mutex_;
    std::condition_variable changed_;
    std::unique_ptr<rfb::ServerSession> session_;
    bool ended_ = false;
    bool clientRecords_ = false;
    Printer printer_;
    FileExchange files_;
    std::thread thread_;  ///< The last member, because the thread uses the others.
};

}  // namespace solidvnc::test
