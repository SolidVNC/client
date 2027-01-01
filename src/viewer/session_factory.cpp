// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/session_factory.h"

#include <chrono>
#include <utility>

#include "solidvnc/base/error.h"
#include "solidvnc/base/tcp_stream.h"
#include "solidvnc/ica/client_session.h"
#include "solidvnc/rfb/client_session.h"
#include "solidvnc/video/video_codec.h"
#ifdef SOLIDVNC_RDP
#include "solidvnc/rdp/client_session.h"
#else
#include "solidvnc/rdp/native_session.h"
#endif
#include "viewer/computer_name.h"
#include "viewer/sound_output.h"

namespace solidvnc::viewer {
namespace {

/** The maximum time to connect to one network address. */
constexpr std::chrono::seconds kConnectTime{15};

/** The value of minimumKeyBits for the option "require-256-bit". */
constexpr int kStrongKey = 256;

/**
 * Make a session for an RDP server. Refer to makeSession() for the parameters.
 */
std::unique_ptr<Session> makeRdpSession(const Endpoint& server, const ViewerOptions& options, Size screen,
                                        SessionListener& listener, const std::atomic<bool>& stop) {
    rdp::ClientOptions settings;
    settings.desktopSize = {screen.width & ~1, screen.height};  // RDP needs an even width.
    if (options.require256Bit) settings.minimumKeyBits = kStrongKey;
    settings.clientName = computerName();
    // A server must not send sound that nobody can hear.
    settings.sound = options.sound && makeSoundOutput() != nullptr;
#ifdef SOLIDVNC_RDP
    static_cast<void>(stop);
    return std::make_unique<rdp::ClientSession>(server, listener, settings);
#else
    // FreeRDP is not available for telephones and old computers. The old ones also need less data.
#if !defined(__ANDROID__) && !defined(__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__)
    settings.colorBits = 16;
#endif
    return std::make_unique<rdp::NativeSession>(TcpStream::connect(server, kConnectTime, &stop), server.host,
                                                listener, settings);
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

std::unique_ptr<Session> makeVncSession(std::unique_ptr<Stream> stream, const ViewerOptions& options,
                                        SessionListener& listener, int minimumBits) {
    rfb::ClientOptions settings;
    settings.minimumKeyBits = options.require256Bit ? kStrongKey : minimumBits;
    settings.shared = options.shared;
    settings.features = Feature::Recording;
    if (options.chat) settings.features = settings.features | Feature::Chat;
    if (options.files) settings.features = settings.features | Feature::FilesToServer | Feature::FilesToClient;
    if (options.printing) settings.features = settings.features | Feature::Printing;
    if (options.sound) settings.features = settings.features | Feature::Sound;
    if (options.video) settings.video = video::systemCodec();
    settings.encodings = encodingList(options.encoding);
    return std::make_unique<rfb::ClientSession>(std::move(stream), listener, std::move(settings));
}

std::unique_ptr<Session> makeSession(const ServerAddress& server, const ViewerOptions& options, Size screen,
                                     SessionListener& listener, const std::atomic<bool>& stop) {
    switch (server.protocol) {
        case Protocol::Rdp: return makeRdpSession(server.endpoint, options, screen, listener, stop);
        case Protocol::Ica: return makeIcaSession(server.endpoint, options, screen, listener, stop);
        case Protocol::Vnc:
        case Protocol::Code: break;
    }
    return makeVncSession(TcpStream::connect(server.endpoint, kConnectTime, &stop), options, listener);
}

}  // namespace solidvnc::viewer
