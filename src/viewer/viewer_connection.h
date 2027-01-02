// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <chrono>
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
#include "viewer/gateway.h"
#include "viewer/printer_output.h"
#include "viewer/server_trust.h"
#include "viewer/single_sign_on.h"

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
    std::string gateway{};    ///< The address of the gateway, if the question is about the gateway.
};
/**
 * Answer this event with ViewerConnection::answerCredentials() or signInWith().
 * The list of tokens has only the account services that this computer can use.
 */
struct CredentialsNeeded { CredentialRequest request; };
/** Open the address in the web browser of the user. BrowserDone tells when the user completed the sign-in. */
struct BrowserNeeded {
    std::string address;
    std::string service;  ///< The name of the account service for the user.
};
struct BrowserDone {};
/**
 * The server asks for more data, for example for a code. Show that the text
 * comes from the server. Answer this event with ViewerConnection::answerQuestions().
 */
struct QuestionsNeeded { SignInQuestions request; };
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
/** A print job of the server is at the printer of this computer, or had a failure. */
struct Printed {
    std::string title;  ///< The name of the document. It has no control characters.
    std::string error;  ///< For the user. It is empty after a success.
};
/** The steps of a recording by the user of this viewer. */
enum class RecordingStep {
    Started,
    Ended,
    Failed,        ///< There is no recording, or it ended too early.
    NotPermitted,  ///< The other computer does not permit it. The recording did not start, or it ended.
    TellPeople     ///< The program cannot tell the people at the other computer. The user must do this first.
};
/** The result of ViewerConnection::startRecording(), or the end of the recording. */
struct RecordingChanged {
    RecordingStep step;
    std::string message;  ///< For the user, only for RecordingStep::Failed.
};
/** The other computer started or ended a recording of the session. Show this to the user all of the time. */
struct OtherRecording { bool on; };
struct Bell {};
/** The computer got the packets that start it. The program now tries to connect until it answers. */
struct Waking {};
/** The last event. */
struct Ended {
    SessionResult result;
    /** The computer did not answer, and the program can start it. Refer to SavedConnection::wake. */
    bool canWake = false;
};
}  // namespace event

using Event = std::variant<event::Connected, event::SecurityKnown, event::IdentityKnown,
                           event::TrustNeeded, event::CredentialsNeeded, event::BrowserNeeded,
                           event::BrowserDone, event::QuestionsNeeded, event::NameChanged,
                           event::SizeChanged, event::CursorChanged, event::ClipboardChanged,
                           event::ChatChanged, event::ChatReceived, event::ChatSent, event::FilesChanged,
                           event::TransfersChanged, event::Printed, event::RecordingChanged, event::OtherRecording,
                           event::Bell, event::Waking, event::Ended>;

/** The condition of a recording that the viewer plays. */
struct Playback {
    std::uint32_t position = 0;  ///< In milliseconds.
    std::uint32_t duration = 0;  ///< In milliseconds.
    double speed = 1;
    bool paused = false;
};

/** The parts of this computer that a connection uses. A test can replace them. */
struct LocalParts {
    std::string downloads = {};  ///< The directory for the received files. If it is empty, this is the usual one.
    std::shared_ptr<SingleSignOn> signOn = std::make_shared<SingleSignOn>();
    PrinterFactory printer = makePrinterOutput;
    GatewaySettings gateway = {};  ///< Finds the computers with a code.
    std::string wakeList = {};     ///< The file with the network cards of the computers. If it is empty, there is none.
    std::chrono::milliseconds wakeTime = std::chrono::minutes(2);  ///< The maximum time until a computer is on.
};

/**
 * A connection to a remote computer, for one viewer.
 *
 * The object has its own threads for the network. Thus no function of this
 * class waits for the network, and an interface can always answer the user.
 * All functions are for the thread of the interface.
 *
 * When there is something new, the object calls the wake function. The
 * interface then calls takeEvents() and SharedPicture::takeDamage().
 *
 * It can also play a recording, in the same way as a connection.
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
     * @param parts   The parts of this computer.
     * @throws std::invalid_argument  The address or a setting is not correct.
     */
    ViewerConnection(const SavedConnection& target, ServerTrust trust, Wake wake,
                     Size screen = kUsualScreen, LocalParts parts = {});

    /** The size to ask for if there is no local screen, for example in the command-line viewer. */
    static constexpr Size kUsualScreen{1024, 768};

    /** End the connection, and wait until the printer has the print jobs. */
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
     * Answer a CredentialsNeeded event with an account service. The
     * BrowserNeeded event comes next.
     * @param service  One of CredentialRequest::tokens.
     */
    void signInWith(TokenMethod service);

    /**
     * Give the answer to a QuestionsNeeded event.
     * @param answers  One answer for each question, or nothing to stop.
     */
    void answerQuestions(std::optional<std::vector<std::string>> answers);

    /** Get the path of the data, or nothing if the connection does not use the gateway. */
    std::optional<p2p::DirectPath> path() const;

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
     * Record the session. The RecordingChanged event gives the result.
     * @param path       The UTF-8 path of the new file.
     * @param peopleKnow  True if the user told the people at the other computer.
     */
    void startRecording(std::string path, bool peopleKnow);

    /** End the recording. */
    void stopRecording();

    /** Get the condition of the recording that the viewer plays, or nothing for a connection. */
    std::optional<Playback> playback() const;

    /**
     * Make or end a pause of the recording that the viewer plays.
     * @param on  True to start the pause.
     */
    void pause(bool on);

    /**
     * Change the speed of the recording that the viewer plays.
     * @param speed  1 is the usual speed.
     */
    void setSpeed(double speed);

    /**
     * Go to a different time of the recording that the viewer plays.
     * @param time  The time in milliseconds. A time after the end is the end.
     */
    void seek(std::uint32_t time);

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
