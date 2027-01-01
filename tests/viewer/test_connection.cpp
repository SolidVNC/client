// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

#include "fake_server.h"
#include "local_server.h"
#include "screens.h"
#include "solidvnc/ica/framing.h"
#include "solidvnc/rfb/encodings.h"
#include "viewer/keyboard.h"
#include "viewer/server_address.h"
#include "viewer/viewer_connection.h"

using namespace solidvnc;
using namespace solidvnc::viewer;
using solidvnc::test::LocalServer;
using solidvnc::test::ServerScript;

namespace {

constexpr Size kScreen{64, 48};

/** A viewer that waits for events in the thread of the test. */
class TestViewer {
public:
    /**
     * Start to connect.
     * @param address  The address of the server.
     * @param options  The settings.
     */
    explicit TestViewer(const std::string& address, const ViewerOptions& options = {})
        : connection({address, options}, ServerTrust("no-such-file.txt"), [this] {
              const std::scoped_lock lock(mutex_);
              woken_ = true;
              changed_.notify_all();
          }) {}

    /** Wait for the next event of a type. The other events before it go away. */
    template <class T>
    T next() {
        while (true) {
            for (; position_ < events_.size(); ++position_) {
                if (const auto* found = std::get_if<T>(&events_[position_])) {
                    ++position_;
                    return *found;
                }
            }
            sleep();
            events_ = connection.takeEvents();
            position_ = 0;
        }
    }

    /** Wait for damage in the picture. */
    std::vector<Rect> nextDamage() {
        while (true) {
            auto damage = connection.picture().takeDamage();
            if (!damage.empty()) return damage;
            sleep();
        }
    }

private:
    /** Wait for the wake function. */
    void sleep() {
        std::unique_lock lock(mutex_);
        REQUIRE(changed_.wait_for(lock, std::chrono::seconds(20), [this] { return woken_; }));
        woken_ = false;
    }

    std::mutex mutex_;
    std::condition_variable changed_;
    bool woken_ = false;
    std::vector<Event> events_;
    std::size_t position_ = 0;

public:
    ViewerConnection connection;  ///< The last member, because its threads use the others.
};

/**
 * Accept a viewer, and do the start of the protocol without a password.
 * @param server  The server.
 */
void acceptViewer(LocalServer& server) {
    server.accept();
    server.send(ServerScript().handshake(kScreen, "test computer"));
    server.receive(12 + 1 + 1);  // The version, the security type and the shared flag
}

/**
 * Read client messages until one has a given type.
 * @param server  The server.
 * @param wanted  The message type.
 * @return The message without its type. It is empty if the connection ended.
 */
std::vector<std::uint8_t> nextMessage(LocalServer& server, std::uint8_t wanted) {
    while (true) {
        const auto type = server.receive(1);
        if (type.empty()) return {};
        std::vector<std::uint8_t> body;
        const auto number = [&](std::size_t at) { return static_cast<std::size_t>(body[at]) << 8 | body[at + 1]; };
        switch (type[0]) {
            case 0: body = server.receive(19); break;  // SetPixelFormat
            case 2:                                    // SetEncodings
                body = server.receive(3);
                server.receive(number(1) * 4);
                break;
            case 3: body = server.receive(9); break;  // FramebufferUpdateRequest
            case 4: body = server.receive(7); break;  // KeyEvent
            case 5: body = server.receive(5); break;  // PointerEvent
            case 6: {                                 // ClientCutText
                body = server.receive(7);
                const auto text = server.receive(number(5));
                body.insert(body.end(), text.begin(), text.end());
                break;
            }
            default: FAIL("The client sent an unknown message.");
        }
        if (type[0] == wanted) return body;
    }
}

}  // namespace

TEST_CASE("ViewerConnection gives the events and the picture") {
    LocalServer server;
    TestViewer viewer(server.address());
    acceptViewer(server);
    CHECK(viewer.next<event::NameChanged>().name == "test computer");
    viewer.next<event::Connected>();

    const Framebuffer screen = test::blockScreen(kScreen, 5, 1);
    const Rect full{0, 0, kScreen.width, kScreen.height};
    const auto raw = test::makeEncoder(rfb::encoding::kRaw);
    server.send(ServerScript().update(1).pixels(*raw, screen, full));
    CHECK(viewer.nextDamage() == std::vector{full});
    CHECK(viewer.connection.picture().read(
        [&](const Framebuffer& picture) { return test::samePicture(picture, screen); }));

    server.close();
    CHECK(viewer.next<event::Ended>().result.reason != EndReason::Stopped);
    // The input after the end is not an error.
    viewer.connection.sendKey('a', true);
    viewer.connection.flush();
}

TEST_CASE("Each encoding gives the correct picture") {
    for (const std::string& name : optionValues(*findOption("encoding"))) {
        if (name == ViewerOptions{}.encoding) continue;
        CAPTURE(name);
        LocalServer server;
        ViewerOptions options;
        options.encoding = name;
        TestViewer viewer(server.address(), options);
        acceptViewer(server);
        viewer.next<event::Connected>();
        const Framebuffer screen = test::blockScreen(kScreen, 5, 1);
        const Rect full{0, 0, kScreen.width, kScreen.height};
        const auto encoder = test::makeEncoder(encodingList(name).back());
        server.send(ServerScript().update(1).pixels(*encoder, screen, full));
        viewer.nextDamage();
        CHECK(viewer.connection.picture().read(
            [&](const Framebuffer& picture) { return test::samePicture(picture, screen); }));
    }
}

TEST_CASE("ViewerConnection sends the input in the correct sequence") {
    LocalServer server;
    TestViewer viewer(server.address());
    acceptViewer(server);
    viewer.next<event::Connected>();
    viewer.connection.sendKeys({keysym::kControlLeft, 'c'});
    viewer.connection.sendPointer({10, 20}, 1);
    viewer.connection.sendClipboard("text");

    const std::vector<std::vector<std::uint8_t>> keys{
        {1, 0, 0, 0, 0, 0xFF, 0xE3}, {1, 0, 0, 0, 0, 0, 'c'}, {0, 0, 0, 0, 0, 0, 'c'}, {0, 0, 0, 0, 0, 0xFF, 0xE3}};
    for (const auto& key : keys) CHECK(nextMessage(server, 4) == key);
    CHECK(nextMessage(server, 5) == std::vector<std::uint8_t>{1, 0, 10, 0, 20});
    const auto text = nextMessage(server, 6);
    CHECK(std::string(text.end() - 4, text.end()) == "text");
}

TEST_CASE("View-only sends no keys") {
    LocalServer server;
    ViewerOptions options;
    options.viewOnly = true;
    TestViewer viewer(server.address(), options);
    acceptViewer(server);
    viewer.next<event::Connected>();
    viewer.connection.sendKey('a', true);
    viewer.connection.flush();
    viewer.connection.setViewOnly(false);
    viewer.connection.sendKey('b', true);
    CHECK(nextMessage(server, 4).back() == 'b');
}

TEST_CASE("A server cannot fill the memory with events") {
    LocalServer server;
    TestViewer viewer(server.address());
    acceptViewer(server);
    viewer.next<event::Connected>();
    constexpr int kCount = 1000;
    ServerScript script;
    for (int i = 0; i < kCount; ++i) script.u8(2).u8(3).pad(3).u32(1).text("a");  // Bell and clipboard
    script.u8(3).pad(3).u32(4).text("last");
    server.send(script);

    std::size_t count = 0;
    std::string text;
    while (text != "last") {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        const auto events = viewer.connection.takeEvents();
        count = std::max(count, events.size());
        for (const Event& item : events) {
            if (const auto* clipboard = std::get_if<event::ClipboardChanged>(&item)) text = clipboard->text;
        }
    }
    CHECK(count <= 5);
}

TEST_CASE("The user can cancel the sign-in") {
    LocalServer server;
    TestViewer viewer(server.address());
    server.accept();
    ServerScript script;
    script.text("RFB 003.008\n").u8(1).u8(2).pad(16);  // The VNC password
    server.send(script);
    CHECK_FALSE(viewer.next<event::CredentialsNeeded>().request.needsUserName);

    SUBCASE("No answer") {
        viewer.connection.answerCredentials(std::nullopt);
        CHECK(viewer.next<event::Ended>().result.reason == EndReason::Cancelled);
    }
    SUBCASE("Stop during the question") {
        viewer.connection.stop();
        CHECK(viewer.next<event::Ended>().result.reason == EndReason::Stopped);
    }
    SUBCASE("Delete the connection during the question") {}
}

TEST_CASE("Require 256-bit refuses a server without encryption") {
    LocalServer server;
    ViewerOptions options;
    options.require256Bit = true;
    TestViewer viewer(server.address(), options);
    server.accept();
    server.send(ServerScript().handshake(kScreen));
    CHECK(viewer.next<event::Ended>().result.reason == EndReason::EncryptionFailed);
}

TEST_CASE("A connection that is not possible gives an error") {
    TestViewer viewer("127.0.0.1::1");
    const SessionResult result = viewer.next<event::Ended>().result;
    CHECK(result.reason == EndReason::NetworkError);
    CHECK_FALSE(result.message.empty());
    CHECK_THROWS_AS(TestViewer("pc:wrong"), std::invalid_argument);
}

TEST_CASE("SharedPicture joins the damage of a slow interface") {
    SharedPicture shared;
    Framebuffer picture;
    picture.resize(kScreen);
    const Rect full{0, 0, kScreen.width, kScreen.height};
    shared.update(picture, {{0, 0, 1, 1}});
    CHECK(shared.takeDamage() == std::vector{full});
    shared.update(picture, {{1, 1, 2, 2}});
    shared.update(picture, {{5, 5, 2, 2}});
    CHECK(shared.takeDamage() == std::vector<Rect>{{1, 1, 2, 2}, {5, 5, 2, 2}});
    for (int i = 0; i < 2000; ++i) shared.update(picture, {{1, 1, 2, 2}});
    CHECK(shared.takeDamage().size() <= 512);
}

#ifdef __linux__
TEST_CASE("ViewerConnection stops while a computer does not answer") {
    // The server does not accept. Linux ignores new connections when the queue is full.
    LocalServer server;
    std::vector<std::unique_ptr<TestViewer>> viewers;
    for (int i = 0; i < 6; ++i) viewers.push_back(std::make_unique<TestViewer>(server.address()));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));

    const auto start = std::chrono::steady_clock::now();
    for (const auto& viewer : viewers) viewer->connection.stop();
    for (const auto& viewer : viewers) {
        CHECK(viewer->next<event::Ended>().result.reason == EndReason::Stopped);
    }
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(5));
}
#endif

TEST_CASE("An RDP address uses RDP, or tells that the program does not have it") {
    LocalServer server;
    TestViewer viewer("rdp://" + server.address());
    if (!hasRdp()) {
        CHECK(viewer.next<event::Ended>().result.reason == EndReason::Unsupported);
        return;
    }
    server.accept();
    // An RDP client speaks first. Its first message is a TPKT with version 3.
    const auto start = server.receive(2);
    REQUIRE(start.size() == 2);
    CHECK(start[0] == 3);
    CHECK(start[1] == 0);
    // The server gives no answer, thus the end must not wait for it.
}

TEST_CASE("The end of an RDP connection has the correct reason") {
    if (!hasRdp()) return;
    TestViewer viewer([] {
        LocalServer server;  // It stops immediately, thus nobody listens.
        return "rdp://" + server.address();
    }());
    // The RDP library reports the error, and the program must know its type.
    const EndReason reason = viewer.next<event::Ended>().result.reason;
    CHECK(reason != EndReason::InternalError);
    CHECK(reason != EndReason::Stopped);
}

TEST_CASE("A Citrix address uses ICA") {
    LocalServer server;
    TestViewer viewer("ica://" + server.address());
    server.accept();
    // The two computers send the same bytes at the start.
    const std::vector<std::uint8_t> greeting(ica::kGreeting.begin(), ica::kGreeting.end());
    server.send(ByteWriter().bytes(greeting));
    CHECK(server.receive(greeting.size()) == greeting);
    viewer.connection.stop();
    CHECK(viewer.next<event::Ended>().result.reason == EndReason::Stopped);
}

TEST_CASE("A Citrix address is not permitted if the encryption must have 256 bits") {
    const LocalServer server;
    ViewerOptions options;
    options.require256Bit = true;
    TestViewer viewer("ica://" + server.address(), options);
    CHECK(viewer.next<event::Ended>().result.reason == EndReason::EncryptionFailed);
}
