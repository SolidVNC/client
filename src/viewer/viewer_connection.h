// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "solidvnc/base/session.h"
#include "solidvnc/files/file_exchange.h"
#include "viewer/connection_file.h"
#include "viewer/server_trust.h"

namespace solidvnc::viewer {

/** The remote picture. The network thread changes it, and the interface thread draws it. */
class SharedPicture {
public:
    /**
     * Copy the areas that changed.
     * @param picture  The new picture.
     * @param damage   The areas.
     */
    void update(const Framebuffer& picture, const std::vector<Rect>& damage);

    /**
     * Get the areas that changed after the last call.
     *
     * If the network is faster than the interface, areas from more than one
     * update come together. Then the interface draws them one time.
     */
    std::vector<Rect> takeDamage();

    /**
     * Use the picture while no other thread changes it.
     * @param action  A function with a const Framebuffer& parameter.
     */
    template <class Action>
    auto read(Action action) const {
        const std::scoped_lock lock(mutex_);
        return action(static_cast<const Framebuffer&>(picture_));
    }

private:
    mutable std::mutex mutex_;
    Framebuffer picture_;
    std::vector<Rect> damage_;
};

/** The events of a connection, in the sequence that they occur. */
namespace event {
struct Connected {};
struct SecurityKnown { SecurityInfo security; };
struct IdentityKnown { ServerIdentity identity; };
/** Answer this event with ViewerConnection::answerTrust(). */
struct TrustNeeded {
    TrustQuestion question;
    ServerIdentity identity;  ///< It is empty for TrustQuestion::Missing.
};
/** Answer this event with ViewerConnection::answerCredentials(). */
struct CredentialsNeeded { CredentialRequest request; };
struct NameChanged { std::string name; };
struct SizeChanged { Size size; };
struct CursorChanged { CursorImage cursor; };
struct ClipboardChanged { std::string text; };
/** The other computer permitted or stopped the chat. At the start, there is none. */
struct ChatChanged { bool available; };
struct ChatReceived {
    std::string text;
    std::string sender;  ///< It is empty for the person at the server.
};
/** The result of ViewerConnection::sendChat(). */
struct ChatSent {
    std::string text;
    bool sent;
};
/** The other computer permitted or stopped the files. At the start, it permits none. */
struct FilesChanged { bool canSend; };
/** The list of the file transfers changed. Refer to ViewerConnection::transfers(). */
struct TransfersChanged {};
struct Bell {};
/** The last event. */
struct Ended { SessionResult result; };
}  // namespace event

using Event = std::variant<event::Connected, event::SecurityKnown, event::IdentityKnown,
                           event::TrustNeeded, event::CredentialsNeeded, event::NameChanged,
                           event::SizeChanged, event::CursorChanged, event::ClipboardChanged,
                           event::ChatChanged, event::ChatReceived, event::ChatSent, event::FilesChanged,
                           event::TransfersChanged, event::Bell, event::Ended>;

/**
 * A connection to a remote computer, for one viewer.
 *
 * The object has its own threads for the network. Thus no function of this
 * class waits for the network, and an interface can always answer the user.
 * All functions are for the thread of the interface.
 *
 * When there is something new, the object calls the wake function. The
 * interface then calls takeEvents() and SharedPicture::takeDamage().
 */
class ViewerConnection {
public:
    /** Tells the interface about new events. The call comes from a different thread. */
    using Wake = std::function<void()>;

    /**
     * Start to connect.
     * @param target  The computer and the settings.
     * @param trust   The certificates that the user accepted before.
     * @param wake    The wake function. There are no calls after the destructor.
     * @param screen  The size to ask for, if the server makes a new screen for each user.
     * @param downloads  The directory for the received files, or an empty text
     *                for the usual one of the user.
     * @throws std::invalid_argument  The address or a setting is not correct.
     */
    ViewerConnection(const SavedConnection& target, ServerTrust trust, Wake wake,
                     Size screen = kUsualScreen, std::string downloads = {});

    /** The size to ask for if there is no local screen, for example in the command-line viewer. */
    static constexpr Size kUsualScreen{1024, 768};

    /** End the connection. */
    ~ViewerConnection();
    ViewerConnection(const ViewerConnection&) = delete;
    ViewerConnection& operator=(const ViewerConnection&) = delete;

    /** Get the new events. */
    std::vector<Event> takeEvents();

    /** Get the remote picture. */
    SharedPicture& picture() noexcept;

    /** End the connection. The Ended event tells when it is done. */
    void stop();

    /**
     * Give the answer to a TrustNeeded event.
     * @param accept  True to continue. The next time, there is no question.
     */
    void answerTrust(bool accept);

    /**
     * Give the answer to a CredentialsNeeded event.
     * @param credentials  The data for the sign-in, or nothing to stop.
     */
    void answerCredentials(std::optional<Credentials> credentials);

    /**
     * Set the view-only mode.
     * @param on  True to send no keys and no mouse data.
     */
    void setViewOnly(bool on);

    /**
     * Send a key.
     * @param keysym  The X11 key symbol.
     * @param down    True if the key goes down.
     */
    void sendKey(std::uint32_t keysym, bool down);

    /**
     * Push a key combination, then release it.
     * @param keysyms  The key symbols.
     */
    void sendKeys(const std::vector<std::uint32_t>& keysyms);

    /**
     * Send the mouse data. If the network is slow, some movements are not
     * sent. The buttons are always sent.
     * @param position  The position in the remote picture.
     * @param buttons   The PointerButton values of the buttons that are down.
     */
    void sendPointer(Point position, std::uint8_t buttons);

    /**
     * Send text for the remote clipboard.
     * @param text  The UTF-8 text.
     */
    void sendClipboard(std::string text);

    /**
     * Send a chat message. The ChatSent event gives the result.
     * @param text  The UTF-8 text, with up to kMaxChat bytes.
     */
    void sendChat(std::string text);

    /**
     * Send files and folders. The TransfersChanged event shows that they are in the list.
     * @param paths  The UTF-8 paths.
     */
    void sendFiles(std::vector<std::string> paths);

    /**
     * Send files that are known already.
     * @param files  The files. Refer to filesToSend().
     */
    void sendFiles(std::vector<FileToSend> files);

    /** Get the file transfers, with the oldest one first. */
    std::vector<FileTransfer> transfers() const;

    /**
     * Accept a file that the other computer offers.
     * @param transfer  The number of the transfer.
     */
    void acceptFile(TransferNumber transfer);

    /** Accept all files of this connection, now and later. */
    void acceptAllFiles();

    /**
     * Stop a transfer, or refuse an offered file.
     * @param transfer  The number of the transfer.
     */
    void stopFile(TransferNumber transfer);

    /** Remove the transfers that ended from the list. */
    void clearTransfers();

    /**
     * Ask the server for a different screen size.
     * @param size  The new size.
     */
    void requestSize(Size size);

    /**
     * Wait until all of the input is sent, or the connection ended.
     * Do not call this function from an interface with windows.
     */
    void flush();

private:
    class Worker;
    std::shared_ptr<Worker> worker_;
};

}  // namespace solidvnc::viewer
