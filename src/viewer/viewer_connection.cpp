// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/viewer_connection.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <thread>
#include <type_traits>
#include <utility>

#include "solidvnc/base/files.h"
#include "solidvnc/files/local_files.h"
#include "solidvnc/p2p/gateway.h"
#include "solidvnc/record/player.h"
#include "solidvnc/record/recording_file.h"
#include "solidvnc/sso/open_id.h"
#include "viewer/print_queue.h"
#include "viewer/session_factory.h"
#include "viewer/session_recording.h"
#include "viewer/sound_output.h"
#include "viewer/wake_list.h"

namespace solidvnc::viewer {
namespace {

/** One input for the server. */
struct KeyInput {
    std::uint32_t keysym;
    bool down;
};
struct PointerInput {
    Point position;
    std::uint8_t buttons;
};
struct ClipboardInput {
    std::string text;
};
struct ChatInput {
    std::string text;
};
struct SizeInput {
    Size size;
};
/** Starts a recording, or ends it if the path is empty. */
struct RecordingInput {
    std::string path;
    bool peopleKnow;
};
/** Tells the server about the printer. */
struct PrinterInput {
    Printer printer;
};
using Input =
    std::variant<KeyInput, PointerInput, ClipboardInput, ChatInput, SizeInput, RecordingInput, PrinterInput>;

/**
 * Send one input to the session.
 * @param session  The session.
 * @param input    The input.
 * @return False if the session cannot send it now.
 */
bool sendInput(Session& session, const Input& input) {
    struct Sender {
        Session& session;
        bool operator()(const KeyInput& key) { return session.sendKey(key.keysym, key.down); }
        bool operator()(const PointerInput& pointer) {
            return session.sendPointer(pointer.position, pointer.buttons);
        }
        bool operator()(const ClipboardInput& clipboard) { return session.sendClipboard(clipboard.text); }
        bool operator()(const ChatInput& chat) { return session.sendChat(chat.text); }
        bool operator()(const SizeInput& change) { return session.requestDesktopSize(change.size); }
        bool operator()(const PrinterInput& change) {
            session.setPrinter(change.printer);
            return true;
        }
        bool operator()(const RecordingInput&) { return false; }  // The worker does this.
    };
    return std::visit(Sender{session}, input);
}

/**
 * Tell if an event replaces an earlier one of the same type.
 * @param item  The event.
 */
bool onlyLastCounts(const Event& item) {
    return std::holds_alternative<event::NameChanged>(item) || std::holds_alternative<event::SizeChanged>(item) ||
           std::holds_alternative<event::CursorChanged>(item) ||
           std::holds_alternative<event::ClipboardChanged>(item) ||
           std::holds_alternative<event::ChatChanged>(item) || std::holds_alternative<event::FilesChanged>(item) ||
           std::holds_alternative<event::TransfersChanged>(item) ||
           std::holds_alternative<event::OtherRecording>(item) || std::holds_alternative<event::Bell>(item);
}

/** The maximum number of chat messages that wait for the interface. */
constexpr int kMaxChatEvents = 100;

/** The number of damaged areas from which the picture draws its full size. */
constexpr std::size_t kMaxDamage = 512;

/** The smallest encryption key for a computer that the gateway found. This also makes an identity necessary. */
constexpr int kCodeKeyBits = 128;

/** The time between two attempts to connect to a computer that starts. */
constexpr std::chrono::seconds kWakePause{2};

}  // namespace

void SharedPicture::update(const Framebuffer& picture, const std::vector<Rect>& damage) {
    const std::scoped_lock lock(mutex_);
    const Size size = picture.size();
    if (picture_.size() != size) {
        picture_ = picture;
        damage_.assign(1, Rect{0, 0, size.width, size.height});
        return;
    }
    for (const Rect& area : damage) {
        for (int y = area.y; y < area.y + area.height; ++y) {
            const Pixel* row = picture.row(y) + area.x;
            std::copy(row, row + area.width, picture_.row(y) + area.x);
        }
    }
    damage_.insert(damage_.end(), damage.begin(), damage.end());
    // Do not let the list grow while the interface cannot draw.
    if (damage_.size() > kMaxDamage) damage_.assign(1, Rect{0, 0, size.width, size.height});
}

std::vector<Rect> SharedPicture::takeDamage() {
    const std::scoped_lock lock(mutex_);
    return std::exchange(damage_, {});
}

/**
 * The part of a connection that the network threads use.
 *
 * The network thread shares the ownership. Thus the interface does not have
 * to wait for a connection attempt that it does not want anymore.
 */
class ViewerConnection::Worker final : public FileExchangeEvents<SessionListener>,
                                       public FileExchangeListener,
                                       public std::enable_shared_from_this<Worker> {
public:
    /**
     * Keep the settings.
     * @param target  The computer and the settings.
     * @param trust   The certificates that the user accepted before.
     * @param wake    The wake function.
     * @param screen  The size to ask for.
     * @param parts   The parts of this computer.
     */
    Worker(const SavedConnection& target, ServerTrust trust, Wake wake, Size screen, LocalParts parts)
        : server_(target.recording ? ServerAddress{} : parseServerAddress(target.address)), playing_(target.recording), source_(target.address), options_(target.options),
          screen_(screen), downloads_(std::move(parts.downloads)), trust_(std::move(trust)), signOn_(std::move(parts.signOn)),
          printer_(std::move(parts.printer)), gateway_(std::move(parts.gateway)),
          wakeList_(std::move(parts.wakeList)), wakeTime_(parts.wakeTime), wakeFirst_(target.wake),
          wake_(std::move(wake)), viewOnly_(target.options.viewOnly) {
        encodingList(options_.encoding);  // This call examines the name.
        if (server_.protocol == Protocol::Code) parseGatewayAddress(gateway_.address);
    }

    /** Start the network thread. */
    void start() {
        thread_ = std::thread([self = shared_from_this()] { self->run(); });
    }

    /** End the connection, and stop the calls of the wake function. */
    void abandon() {
        {
            const std::scoped_lock lock(wakeMutex_);
            wake_ = nullptr;
        }
        stop();
        bool connecting = false;
        {
            const std::scoped_lock lock(mutex_);
            connecting = connecting_;
        }
        // The search for the name of the computer can take many seconds, and
        // nothing can stop it. The thread then ends by itself.
        if (connecting) thread_.detach();
        else thread_.join();
    }

    /** End the connection. */
    void stop() {
        const std::scoped_lock lock(mutex_);
        stopping_ = true;
        if (session_ != nullptr) session_->stop();
        if (cancel_) cancel_();
        changed_.notify_all();
    }

    /**
     * Add an input to the queue.
     * @param input  The input.
     */
    void send(Input input) {
        const std::scoped_lock lock(mutex_);
        if (session_ == nullptr || stopping_) return;
        // A movement replaces the last one if the server did not get it yet.
        const auto* next = std::get_if<PointerInput>(&input);
        auto* last = inputs_.empty() ? nullptr : std::get_if<PointerInput>(&inputs_.back());
        if (next != nullptr && last != nullptr && next->buttons == last->buttons) *last = *next;
        else inputs_.push_back(std::move(input));
        changed_.notify_all();
    }

    /** Refer to ViewerConnection::flush(). */
    void flush() {
        std::unique_lock lock(mutex_);
        changed_.wait(lock, [this] {
            return stopping_ || session_ == nullptr || (inputs_.empty() && !sending_);
        });
    }

    /** Refer to ViewerConnection::setViewOnly(). */
    void setViewOnly(bool on) {
        const std::scoped_lock lock(mutex_);
        viewOnly_ = on;
        if (session_ != nullptr) session_->setViewOnly(on);
    }

    /** Refer to ViewerConnection::answerTrust(). */
    void answerTrust(bool accept) {
        const std::scoped_lock lock(mutex_);
        accepted_ = accept;
        answered_ = true;
        changed_.notify_all();
    }

    /** Refer to ViewerConnection::answerCredentials(). */
    void answerCredentials(std::optional<Credentials> credentials) {
        const std::scoped_lock lock(mutex_);
        credentials_ = std::move(credentials);
        answered_ = true;
        changed_.notify_all();
    }

    /** Refer to ViewerConnection::signInWith(). */
    void signInWith(TokenMethod service) {
        const std::scoped_lock lock(mutex_);
        service_ = std::move(service);
        answered_ = true;
        changed_.notify_all();
    }

    /** Refer to ViewerConnection::answerQuestions(). */
    void answerQuestions(std::optional<std::vector<std::string>> answers) {
        const std::scoped_lock lock(mutex_);
        answers_ = std::move(answers);
        answered_ = true;
        changed_.notify_all();
    }

    /**
     * Send files and folders. The search in a large folder can take some
     * time, thus it has its own thread.
     * @param paths  The paths.
     */
    void sendFiles(std::vector<std::string> paths) {
        if (!options_.files) return;
        useFiles([&](FileExchange&) {
            std::thread([self = shared_from_this(), peer = peer_, paths = std::move(paths)] {
                for (const std::string& path : paths) {
                    for (FileToSend& file : filesToSend(path)) self->files_->send(peer, std::move(file));
                }
            }).detach();
        });
    }

    /**
     * Send files that are known already.
     * @param list  The files.
     */
    void sendFiles(std::vector<FileToSend> list) {
        if (!options_.files) return;
        useFiles([&](FileExchange& files) {
            for (FileToSend& file : list) files.send(peer_, std::move(file));
        });
    }

    /**
     * Use the file transfers, if the connection had some.
     * @param action  The function. Its parameter is the FileExchange.
     */
    template <class Action>
    void useFiles(Action action) {
        const std::scoped_lock lock(mutex_);
        if (files_ != nullptr) action(*files_);
    }

    /**
     * Use the player.
     * @param action  The function. Its parameter is the record::Player.
     * @return False if there is none.
     */
    template <class Action>
    bool usePlayer(Action action) {
        const std::scoped_lock lock(mutex_);
        if (!playing_ || session_ == nullptr) return false;
        action(static_cast<record::Player&>(*session_));
        return true;
    }

    /** Refer to ViewerConnection::playback(). */
    std::optional<Playback> playback() {
        Playback result;
        const bool found = usePlayer([&](const record::Player& player) {
            result = {player.position(), player.duration(), speed_, paused_};
        });
        return found ? std::optional(result) : std::nullopt;
    }

    /** Refer to ViewerConnection::path(). */
    std::optional<p2p::DirectPath> path() {
        const std::scoped_lock lock(mutex_);
        return session_ != nullptr && direct_ != nullptr ? std::optional(direct_->path()) : std::nullopt;
    }

    /** Refer to ViewerConnection::pause(). */
    void pause(bool on) {
        usePlayer([&](record::Player& player) { player.pause(paused_ = on); });
    }

    /** Refer to ViewerConnection::setSpeed(). */
    void setSpeed(double speed) {
        usePlayer([&](record::Player& player) { player.setSpeed(speed_ = speed); });
    }

    /** Accept all files of this connection. */
    void acceptAllFiles() {
        useFiles([this](FileExchange& files) { files.acceptAll(peer_); });
    }

    /** Refer to ViewerConnection::takeEvents(). */
    std::vector<Event> takeEvents() {
        const std::scoped_lock lock(mutex_);
        return std::exchange(events_, {});
    }

    /** Get the remote picture. */
    SharedPicture& picture() noexcept { return picture_; }

    void onStateChanged(SessionState state) override {
        if (state == SessionState::Connected) post(event::Connected{});
    }

    bool onSecurity(const SecurityInfo& info) override {
        connected();
        post(event::SecurityKnown{info});
        if (info.identified) return true;  // onIdentity() examines the server.
        const auto question = trust_.examine(server_.endpoint, nullptr);
        return !question || userAccepts(*question, {});
    }

    bool onIdentity(const ServerIdentity& identity) override {
        post(event::IdentityKnown{identity});
        const auto question = trust_.examine(server_.endpoint, &identity);
        if (!question) return true;
        if (!userAccepts(*question, identity)) return false;
        // The next computer with this one-time code can be a different one.
        if (!hasOneTimeCode(server_)) trust_.accept(server_.endpoint, identity);
        return true;
    }

    std::optional<Credentials> onCredentials(const CredentialRequest& request) override {
        if (auto token = kerberosTokens(request)) return Credentials{{}, {}, std::move(token)};
        CredentialRequest question = request;
        std::erase_if(question.tokens, [this](const TokenMethod& method) {
            return method.type != TokenType::OpenIdConnect || serviceName(method.issuer).empty() ||
                   signOn_->http() == nullptr;
        });
        if (!question.acceptsPassword && question.tokens.empty()) {
            throw AuthenticationError("The other computer accepts no password, and this computer has no account "
                                      "that the other computer accepts.");
        }
        std::optional<TokenMethod> service;
        {
            const std::unique_lock lock = ask(event::CredentialsNeeded{std::move(question)});
            if (!answered_) return std::nullopt;
            service = std::exchange(service_, std::nullopt);
            if (!service) {
                // Do not keep the password in the memory.
                auto result = std::exchange(credentials_, std::nullopt);
                return result;
            }
        }
        return Credentials{{}, {}, signInWithBrowser(*service, request.binding)};
    }

    std::optional<std::vector<std::string>> onQuestions(const SignInQuestions& request) override {
        const std::unique_lock lock = ask(event::QuestionsNeeded{request});
        if (!answered_) return std::nullopt;
        // Do not keep the answers in the memory.
        auto result = std::exchange(answers_, std::nullopt);
        return result;
    }

    void onNameChanged(const std::string& name) override {
        recording_.setName(name);
        post(event::NameChanged{name});
    }

    void onLayoutChanged(Size size, const std::vector<Monitor>&) override {
        post(event::SizeChanged{size});
    }

    void onUpdate(const Framebuffer& picture, const std::vector<Rect>& damage) override {
        picture_.update(picture, damage);
        recording_.update(picture, damage);
        wake();
    }

    void onCursor(const CursorImage& cursor) override {
        recording_.setCursor(cursor);
        post(event::CursorChanged{cursor});
    }
    void onClipboard(const std::string& text) override { post(event::ClipboardChanged{text}); }

    void onFeaturesChanged() override {
        FileExchangeEvents::onFeaturesChanged();
        // Only this thread changes session_, thus it can read it without the mutex.
        post(event::FilesChanged{has(session_->features(), Feature::FilesToServer)});
        post(event::ChatChanged{has(session_->features(), Feature::Chat)});
        if (told_ && !has(session_->features(), Feature::Recording) && recording_.active()) {
            send(RecordingInput{});
            post(event::RecordingChanged{event::RecordingStep::NotPermitted, {}});
        }
    }

    void onChat(const std::string& text, const std::string& sender) override {
        const std::scoped_lock lock(chatMutex_);  // Refer to sendChat().
        recording_.addChat(text, sender);
        post(event::ChatReceived{text, sender});
    }

    void onBell() override { post(event::Bell{}); }

    void onNetworkCards(const std::vector<NetworkCard>& cards) override {
        // The gateway does not send the packets to the network of the computer.
        if (server_.protocol == Protocol::Code) return;
        try {
            wakeList_.remember(server_.endpoint, cards);
        } catch (const std::exception&) {
            // The session is more important than this file.
        }
    }

    void onSound(const SoundFormat& format, std::span<const std::int16_t> samples) override {
        recording_.addSound(format, samples);
        if (sound_) sound_->play(format, samples);
    }

    void onRecordingChanged(bool on) override { post(event::OtherRecording{on}); }

    void onTransfersChanged() override { post(event::TransfersChanged{}); }

    void onPrintJob(const FileTransfer& job) override { prints_->add(job.path, *job.print); }

private:
    /**
     * Send a question to the interface, and wait for the answer or the end.
     * @param question  The event.
     * @return The lock for the answer. answered_ is false if there is none.
     */
    std::unique_lock<std::mutex> ask(Event question) {
        {
            const std::scoped_lock lock(mutex_);
            answered_ = false;
        }
        post(std::move(question));
        std::unique_lock lock(mutex_);
        changed_.wait(lock, [this] { return answered_ || stopping_; });
        return lock;
    }

    /**
     * Get a Kerberos ticket, if the server and the user permit it.
     * @param request  The methods of the server.
     * @return The tokens, or null to use a different method.
     */
    std::shared_ptr<TokenExchange> kerberosTokens(const CredentialRequest& request) {
        const bool offered = std::ranges::find(request.tokens, TokenType::Kerberos, &TokenMethod::type) != request.tokens.end();
        // Kerberos needs the name of the computer, and a code is not a name.
        const bool named = server_.protocol != Protocol::Code;
        if (!offered || !named || !options_.singleSignOn || ticketRefused_) return nullptr;
        setSlow(true);
        auto tokens = signOn_->kerberosTokens(server_.endpoint.host, request.binding);
        setSlow(false);
        ticketUsed_ = tokens != nullptr;
        otherMethods_ = request.acceptsPassword || request.tokens.size() > 1;
        return tokens;
    }

    /**
     * Let the user sign in on the web page of an account service.
     * @param service  The account service.
     * @param binding  CredentialRequest::binding.
     * @return The token.
     */
    std::shared_ptr<TokenExchange> signInWithBrowser(const TokenMethod& service, const SignInBinding& binding) {
        setSlow(true);
        sso::OpenIdSignIn signIn(*signOn_->http(), service, binding);
        post(event::BrowserNeeded{signIn.address(), serviceName(service.issuer)});
        auto token = waitFor([&] { return signIn.wait(); }, [&] { signIn.cancel(); });
        setSlow(false);
        post(event::BrowserDone{});
        return token;
    }

    /**
     * Do a function that needs much time. stop() can end it.
     * @param action  The function.
     * @param cancel  Ends the function. It runs in a different thread.
     * @return The result of the function.
     */
    template <class Action>
    std::invoke_result_t<Action> waitFor(Action action, std::function<void()> cancel) {
        const auto setCancel = [this](std::function<void()> function) {
            const std::scoped_lock lock(mutex_);
            cancel_ = std::move(function);
            if (stopping_ && cancel_) cancel_();
        };
        setCancel(std::move(cancel));
        try {
            auto result = action();
            setCancel(nullptr);
            return result;
        } catch (...) {
            setCancel(nullptr);  // stop() must not use the objects of the caller after this function.
            throw;
        }
    }

    /**
     * Connect to the computer with the code of the user.
     *
     * The gateway does not wait while a user reads its catchphrase. Thus the
     * question comes after the end of the connection to a new gateway, and
     * then the function connects again. The code stays good, because the
     * gateway did not get it.
     */
    std::unique_ptr<p2p::DirectConnection> connectWithCode() {
        const Endpoint gateway = parseGatewayAddress(gateway_.address);
        while (true) {
            std::optional<TrustQuestion> question;
            ServerIdentity found;
            p2p::GatewayOptions settings;
            settings.gateway = gateway;
            settings.accessKey = gateway_.accessKey;
            settings.trust = [&](const ServerIdentity& identity) {
                found = identity;
                question = trust_.examine(gateway, &identity);
                return !question;
            };
            p2p::GatewayClient client(std::move(settings));
            try {
                return waitFor([&] { return client.connect(server_.endpoint.host); }, [&] { client.shutdown(); });
            } catch (const Error&) {
                if (!question) throw;
            }
            if (!userAccepts(*question, found, gateway_.address)) {
                throw CancelledError("The user did not accept the identity of the gateway.");
            }
            trust_.accept(gateway, found);
        }
    }

    /**
     * Ask the user if the server is the correct one.
     * @param question  The reason.
     * @param identity  The identity of the server.
     * @param gateway   The address of the gateway, if the question is about it.
     */
    bool userAccepts(TrustQuestion question, const ServerIdentity& identity, const std::string& gateway = {}) {
        const std::unique_lock lock = ask(event::TrustNeeded{question, identity, gateway});
        return answered_ && accepted_;
    }

    /** Remember that the server answered. */
    void connected() { setSlow(false); }

    /**
     * Tell if the thread does something that stop() cannot stop immediately,
     * for example the search for the name of a computer.
     * @param slow  True at the start, and false at the end.
     */
    void setSlow(bool slow) {
        const std::scoped_lock lock(mutex_);
        connecting_ = slow;
    }

    /** Connect, and operate the session until it ends. */
    void run() {
        SessionResult result;
        // If this computer cannot play the sound, the server must keep it.
        if (options_.sound && server_.protocol != Protocol::Ica) sound_ = makeSoundOutput();
        options_.sound = sound_ != nullptr;
        try {
            result = operate(*connect());
            // This computer can have an account that has no permission there. Then ask for a different one.
            if (result.reason == EndReason::AuthenticationFailed && ticketUsed_ && otherMethods_) {
                ticketRefused_ = true;
                result = operate(*connect());
            }
        } catch (const Error& error) {
            result = {error.reason(), error.what()};
        } catch (const std::exception& error) {
            result = {EndReason::InternalError, error.what()};
        }
        sound_.reset();
        {
            const std::scoped_lock lock(mutex_);
            connecting_ = false;
            if (stopping_) result = {EndReason::Stopped, ""};
        }
        post(event::Ended{std::move(result), canWake_});
    }

    /** Connect to the computer, and remember if the program can start it after a failure. */
    std::unique_ptr<Session> connectToAddress() {
        try {
            return makeSession(server_, options_, screen_, *this, stopping_);
        } catch (const NetworkError&) {
            canWake_ = !wakeList_.cards(server_.endpoint).empty();
            throw;
        }
    }

    /** Start the computer, and try to connect until it answers. */
    std::unique_ptr<Session> wakeAndConnect() {
        const std::vector<NetworkCard> cards = wakeList_.cards(server_.endpoint);
        if (cards.empty()) {
            throw NetworkError("The program does not know how to start this computer. Connect to its SolidVNC server "
                               "one time while the computer is on.");
        }
        const auto end = std::chrono::steady_clock::now() + wakeTime_;
        wakeComputer(cards);
        post(event::Waking{});
        while (true) {
            try {
                auto session = connectToAddress();
                wakeFirst_ = false;  // A second sign-in does not need this.
                return session;
            } catch (const NetworkError& error) {
                if (std::chrono::steady_clock::now() >= end) {
                    throw NetworkError("The computer did not start in time. " + std::string(error.what()));
                }
            }
            std::unique_lock lock(mutex_);
            changed_.wait_for(lock, kWakePause, [this] { return stopping_.load(); });
            if (stopping_) throw CancelledError("The user stopped the connection.");
            lock.unlock();
            // The network can lose a packet, and a computer that is on ignores it.
            wakeComputer(cards);
        }
    }

    /** Connect to the server, or open the recording. */
    std::unique_ptr<Session> connect() {
        if (!playing_ && server_.protocol == Protocol::Code) {
            auto stream = connectWithCode();
            {
                const std::scoped_lock lock(mutex_);
                direct_ = stream.get();
            }
            return makeVncSession(std::move(stream), options_, *this, kCodeKeyBits);
        }
        if (!playing_) return wakeFirst_ ? wakeAndConnect() : connectToAddress();
        auto player = std::make_unique<record::Player>(record::openRecording(source_), *this);
        connected();
        return player;
    }

    /**
     * Operate a session, with a second thread that sends the input.
     * @param session  The session.
     */
    SessionResult operate(Session& session) {
        {
            const std::scoped_lock lock(mutex_);
            if (stopping_) return {};
            session.setViewOnly(viewOnly_);
            session_ = &session;
            if (PeerFiles* const files = session.files(); files != nullptr && (options_.files || options_.printing)) {
                if (downloads_.empty()) downloads_ = downloadsDirectory();
                if (options_.printing) startPrinting(session);
                files_ = std::make_unique<FileExchange>(
                    std::make_unique<LocalFiles>(downloads_, prints_ ? prints_->directory() : std::string()), *this);
                joinFiles(*files_, *files, source_, false);
                peer_ = filePeer();
            }
        }
        std::thread sender([this, &session] { sendInputs(session); });
        SessionResult result = session.run();
        leaveFiles();
        {
            const std::scoped_lock lock(mutex_);
            session_ = nullptr;
            changed_.notify_all();
        }
        sender.join();
        recording_.stop();
        return result;
    }

    /**
     * Prepare the printer for a session. The caller has the lock.
     * @param session  The session.
     */
    void startPrinting(Session& session) {
        if (prints_ != nullptr) {
            session.setPrinter(localPrinter_);  // This is the second sign-in.
            return;
        }
        prints_ = std::make_unique<PrintQueue>(
            printer_, PrintQueue::Events{[this](const Printer& printer) {
                                             {
                                                 const std::scoped_lock lock(mutex_);
                                                 localPrinter_ = printer;
                                             }
                                             send(PrinterInput{printer});
                                         },
                                         [this](const std::string& title, const std::string& error) {
                                             post(event::Printed{title, error});
                                         }});
    }

    /**
     * Start or end a recording.
     * @param session  The session.
     * @param input    The input.
     */
    void record(Session& session, const RecordingInput& input) {
        using event::RecordingStep;
        if (input.path.empty()) {
            const bool stopped = recording_.stop();
            session.announceRecording(false);
            if (stopped) post(event::RecordingChanged{RecordingStep::Ended, {}});
            return;
        }
        if (recording_.active()) return;
        const RecordingNotice notice = session.announceRecording(true);
        if (notice == RecordingNotice::NotPermitted) {
            post(event::RecordingChanged{RecordingStep::NotPermitted, {}});
            return;
        }
        told_ = notice == RecordingNotice::Told;
        if (!told_ && !input.peopleKnow) {
            session.announceRecording(false);
            post(event::RecordingChanged{RecordingStep::TellPeople, {}});
            return;
        }
        try {
            picture_.read([&](const Framebuffer& picture) {
                recording_.start(input.path, picture, [this](const std::string& message) {
                    post(event::RecordingChanged{RecordingStep::Failed, message});
                    send(RecordingInput{});
                });
            });
            post(event::RecordingChanged{RecordingStep::Started, {}});
        } catch (const std::exception& error) {
            session.announceRecording(false);
            post(event::RecordingChanged{RecordingStep::Failed, error.what()});
        }
    }

    /**
     * Send a chat message, and tell the interface.
     * @param session  The session.
     * @param chat     The message.
     */
    void sendChat(Session& session, const ChatInput& chat) {
        // A quick answer must not come before the message in the window and in the recording.
        const std::scoped_lock lock(chatMutex_);
        const bool sent = sendInput(session, chat);
        if (sent) recording_.addChat(chat.text, "Viewer");
        post(event::ChatSent{chat.text, sent});
    }

    /**
     * Send the input from the queue until the session ends. A slow network
     * stops only this thread.
     * @param session  The session.
     */
    void sendInputs(Session& session) {
        std::unique_lock lock(mutex_);
        while (true) {
            changed_.wait(lock, [this] { return session_ == nullptr || !inputs_.empty(); });
            if (session_ == nullptr) return;
            const Input input = std::move(inputs_.front());
            inputs_.pop_front();
            sending_ = true;
            lock.unlock();
            if (const auto* recording = std::get_if<RecordingInput>(&input)) record(session, *recording);
            if (const auto* chat = std::get_if<ChatInput>(&input)) sendChat(session, *chat);
            else sendInput(session, input);
            lock.lock();
            sending_ = false;
            changed_.notify_all();
        }
    }

    /**
     * Add an event, and tell the interface.
     * @param item  The event.
     */
    void post(Event item) {
        {
            const std::scoped_lock lock(mutex_);
            // A server can send these again and again. Only the last one is
            // important, thus do not let the list grow.
            if (onlyLastCounts(item)) {
                std::erase_if(events_, [&](const Event& old) { return old.index() == item.index(); });
            }
            events_.push_back(std::move(item));
            limitChat();
        }
        wake();
    }

    /**
     * Remove the oldest chat message if there are too many. A server can send
     * them faster than the interface shows them. The caller has the lock.
     */
    void limitChat() {
        const auto isChat = [](const Event& item) { return std::holds_alternative<event::ChatReceived>(item); };
        if (!isChat(events_.back()) || std::count_if(events_.begin(), events_.end(), isChat) <= kMaxChatEvents) return;
        events_.erase(std::find_if(events_.begin(), events_.end(), isChat));
    }

    /** Call the wake function. */
    void wake() {
        const std::scoped_lock lock(wakeMutex_);
        if (wake_) wake_();
    }

    ServerAddress server_;
    const bool playing_;  ///< The session is a record::Player, and source_ is its path.
    std::string source_;  ///< The address as the user wrote it. A part of a file continues only for the same one.
    ViewerOptions options_;
    Size screen_;
    std::string downloads_;
    ServerTrust trust_;
    SharedPicture picture_;
    SessionRecording recording_;
    std::atomic<bool> told_{false};  ///< The other computer shows that this computer records.
    std::unique_ptr<SoundOutput> sound_;  ///< Only the network thread uses it.
    const std::shared_ptr<SingleSignOn> signOn_;
    const PrinterFactory printer_;
    const GatewaySettings gateway_;
    const WakeList wakeList_;
    const std::chrono::milliseconds wakeTime_;
    bool wakeFirst_;        ///< Start the computer before the program connects.
    bool canWake_ = false;  ///< The computer did not answer, and its network cards are known.
    // Only the network thread uses these.
    bool ticketUsed_ = false;     ///< The program sent a Kerberos ticket.
    bool ticketRefused_ = false;  ///< The server did not accept it.
    bool otherMethods_ = false;   ///< The server has more methods than Kerberos.
    std::thread thread_;

    std::mutex chatMutex_;  ///< Keeps the sequence of the chat messages.
    std::mutex wakeMutex_;
    Wake wake_;

    /** The connection attempt reads it without the mutex. All other uses need the mutex. */
    std::atomic<bool> stopping_{false};

    /** Protects all of the members below. */
    std::mutex mutex_;
    std::condition_variable changed_;
    std::vector<Event> events_;
    std::deque<Input> inputs_;
    Session* session_ = nullptr;
    p2p::DirectConnection* direct_ = nullptr;  ///< The connection of session_, if the gateway found the computer.
    std::optional<Credentials> credentials_;
    std::optional<TokenMethod> service_;  ///< The user selected this account service.
    std::optional<std::vector<std::string>> answers_;
    std::function<void()> cancel_;  ///< Ends the function that waitFor() does.
    bool answered_ = false;
    bool accepted_ = false;
    bool sending_ = false;
    bool connecting_ = true;
    bool viewOnly_;
    double speed_ = 1;
    bool paused_ = false;
    PeerNumber peer_ = 0;                  ///< The number of the connection at files_.
    Printer localPrinter_;                 ///< The printer that the server can use. It has no name if there is none.
    std::unique_ptr<PrintQueue> prints_;   ///< Its thread uses the members above.
    std::unique_ptr<FileExchange> files_;  ///< The last member, because its threads use the others.
};

ViewerConnection::ViewerConnection(const SavedConnection& target, ServerTrust trust, Wake wake, Size screen,
                                   LocalParts parts)
    : worker_(std::make_shared<Worker>(target, std::move(trust), std::move(wake), screen, std::move(parts))) {
    worker_->start();
}

ViewerConnection::~ViewerConnection() { worker_->abandon(); }

std::vector<Event> ViewerConnection::takeEvents() { return worker_->takeEvents(); }
SharedPicture& ViewerConnection::picture() noexcept { return worker_->picture(); }
void ViewerConnection::stop() { worker_->stop(); }
void ViewerConnection::setViewOnly(bool on) { worker_->setViewOnly(on); }
void ViewerConnection::flush() { worker_->flush(); }
void ViewerConnection::answerTrust(bool accept) { worker_->answerTrust(accept); }

void ViewerConnection::answerCredentials(std::optional<Credentials> credentials) {
    worker_->answerCredentials(std::move(credentials));
}

void ViewerConnection::signInWith(TokenMethod service) { worker_->signInWith(std::move(service)); }

void ViewerConnection::answerQuestions(std::optional<std::vector<std::string>> answers) {
    worker_->answerQuestions(std::move(answers));
}

void ViewerConnection::sendKey(std::uint32_t keysym, bool down) {
    worker_->send(KeyInput{keysym, down});
}

void ViewerConnection::sendKeys(const std::vector<std::uint32_t>& keysyms) {
    for (const std::uint32_t symbol : keysyms) sendKey(symbol, true);
    for (auto symbol = keysyms.rbegin(); symbol != keysyms.rend(); ++symbol) sendKey(*symbol, false);
}

void ViewerConnection::sendPointer(Point position, std::uint8_t buttons) {
    worker_->send(PointerInput{position, buttons});
}

void ViewerConnection::sendClipboard(std::string text) {
    worker_->send(ClipboardInput{std::move(text)});
}

void ViewerConnection::sendChat(std::string text) { worker_->send(ChatInput{std::move(text)}); }

void ViewerConnection::sendFiles(std::vector<std::string> paths) { worker_->sendFiles(std::move(paths)); }

void ViewerConnection::sendFiles(std::vector<FileToSend> files) { worker_->sendFiles(std::move(files)); }

std::vector<FileTransfer> ViewerConnection::transfers() const {
    std::vector<FileTransfer> result;
    worker_->useFiles([&](const FileExchange& files) { result = files.transfers(); });
    return result;
}

void ViewerConnection::acceptFile(TransferNumber transfer) {
    worker_->useFiles([transfer](FileExchange& files) { files.accept(transfer); });
}

void ViewerConnection::acceptAllFiles() { worker_->acceptAllFiles(); }

void ViewerConnection::stopFile(TransferNumber transfer) {
    worker_->useFiles([transfer](FileExchange& files) { files.stop(transfer); });
}

void ViewerConnection::clearTransfers() {
    worker_->useFiles([](FileExchange& files) { files.clear(); });
}

void ViewerConnection::startRecording(std::string path, bool peopleKnow) {
    worker_->send(RecordingInput{std::move(path), peopleKnow});
}

void ViewerConnection::stopRecording() { worker_->send(RecordingInput{}); }

std::optional<Playback> ViewerConnection::playback() const { return worker_->playback(); }

std::optional<p2p::DirectPath> ViewerConnection::path() const { return worker_->path(); }

void ViewerConnection::pause(bool on) { worker_->pause(on); }

void ViewerConnection::setSpeed(double speed) { worker_->setSpeed(speed); }

void ViewerConnection::seek(std::uint32_t time) {
    worker_->usePlayer([time](record::Player& player) { player.seek(time); });
}

void ViewerConnection::requestSize(Size size) { worker_->send(SizeInput{size}); }

}  // namespace solidvnc::viewer
