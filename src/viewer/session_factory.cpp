// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/session_factory.h"

#include <chrono>
#include <utility>

#include "solidvnc/base/error.h"
#include "solidvnc/base/tcp_stream.h"
#include "solidvnc/ica/client_session.h"
#include "solidvnc/rfb/client_session.h"
#ifdef SOLIDVNC_RDP
#include "solidvnc/rdp/client_session.h"
#endif

namespace solidvnc::viewer {
namespace {

/** The maximum time to connect to one network address. */
constexpr std::chrono::seconds kConnectTime{15};

/** The value of minimumKeyBits for the option "require-256-bit". */
constexpr int kStrongKey = 256;

/**
 * Connect to a VNC server. Refer to makeSession() for the parameters.
 */
std::unique_ptr<Session> makeVncSession(const Endpoint& server, const ViewerOptions& options,
                                        SessionListener& listener, const std::atomic<bool>& stop) {
    rfb::ClientOptions settings;
    if (options.require256Bit) settings.minimumKeyBits = kStrongKey;
    settings.shared = options.shared;
    settings.features = Feature::Recording;
    if (options.chat) settings.features = settings.features | Feature::Chat;
    if (options.files) settings.features = settings.features | Feature::FilesToServer | Feature::FilesToClient;
    if (options.printing) settings.features = settings.features | Feature::Printing;
    if (options.sound) settings.features = settings.features | Feature::Sound;
    settings.encodings = encodingList(options.encoding);
    return std::make_unique<rfb::ClientSession>(TcpStream::connect(server, kConnectTime, &stop), listener,
                                                std::move(settings));
}

/**
 * Make a session for an RDP server. Refer to makeSession() for the parameters.
 */
std::unique_ptr<Session> makeRdpSession(const Endpoint& server, const ViewerOptions& options, Size screen,
                                        SessionListener& listener) {
#ifdef SOLIDVNC_RDP
    rdp::ClientOptions settings;
    settings.desktopSize = {screen.width & ~1, screen.height};  // RDP needs an even width.
    if (options.require256Bit) settings.minimumKeyBits = kStrongKey;
    settings.sound = options.sound;
    return std::make_unique<rdp::ClientSession>(server, listener, settings);
#else
    static_cast<void>(server), static_cast<void>(options), static_cast<void>(screen), static_cast<void>(listener);
    throw UnsupportedError("This program cannot connect to Windows Remote Desktop. Use an address without rdp://.");
#endif
}

/**
 * Connect to a Citrix server. Refer to makeSession() for the parameters.
 */
std::unique_ptr<Session> makeIcaSession(const Endpoint& server, const ViewerOptions& options, Size screen,
                                        SessionListener& listener, const std::atomic<bool>& stop) {
    // The core knows no safe encryption of Citrix, thus no server can be satisfactory.
    if (options.require256Bit) {
        throw EncryptionError("A Citrix connection has no 256-bit encryption, and the settings make it necessary.");
    }
    ica::ClientOptions settings;
    settings.screen = screen;
    return std::make_unique<ica::ClientSession>(TcpStream::connect(server, kConnectTime, &stop), listener,
                                                std::move(settings));
}

}  // namespace

std::unique_ptr<Session> makeSession(const ServerAddress& server, const ViewerOptions& options, Size screen,
                                     SessionListener& listener, const std::atomic<bool>& stop) {
    switch (server.protocol) {
        case Protocol::Rdp: return makeRdpSession(server.endpoint, options, screen, listener);
        case Protocol::Ica: return makeIcaSession(server.endpoint, options, screen, listener, stop);
        case Protocol::Vnc: break;
    }
    return makeVncSession(server.endpoint, options, listener, stop);
}

}  // namespace solidvnc::viewer
