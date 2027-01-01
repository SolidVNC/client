// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <chrono>
#include <string>
#include <thread>

#include "solidvnc_server.h"
#include "test_viewer.h"
#include "viewer/chat_log.h"

using namespace solidvnc;
using namespace solidvnc::viewer;
using solidvnc::test::SolidVncServer;
using solidvnc::test::TestViewer;

TEST_CASE("ChatLog shows who wrote each message") {
    ChatLog log;
    log.add("09:30", "You", " Hello\n");
    log.add("09:31", "Office\nPC", "first\nsecond\r\n\r\nYou: fourth\x1B");
    CHECK(log.text() ==
          "[09:30] You: Hello\r\n"
          "[09:31] Office: first\r\n    second\r\n    \r\n    You: fourth?\r\n");
}

TEST_CASE("ChatLog forgets the oldest messages") {
    ChatLog log;
    for (int i = 0; i < 1000; ++i) log.add("09:30", "You", "message " + std::to_string(i) + std::string(100, '.'));
    const std::string text = log.text();
    CHECK(text.size() <= ChatLog::kMaxLength);
    CHECK(text.find("message 999.") != std::string::npos);
    CHECK(text.find("message 0.") == std::string::npos);
    log.add("09:31", "You", std::string(kMaxChat * 2, 'x'));
    CHECK(log.text().size() > kMaxChat * 2);  // The last message always stays.
}

TEST_CASE("The viewer can chat with a SolidVNC server") {
    SolidVncServer server({64, 48}, Feature::Chat);
    TestViewer viewer(server.address());
    viewer.next<event::TrustNeeded>();
    viewer.connection.answerTrust(true);
    CHECK(viewer.next<event::ChatChanged>().available);

    viewer.connection.setViewOnly(true);
    viewer.connection.sendChat("Hello");
    const auto sent = viewer.next<event::ChatSent>();
    CHECK(sent.text == "Hello");
    CHECK(sent.sent);
    CHECK(viewer.next<event::ChatReceived>().text == "Answer: Hello");
    REQUIRE(server.sendChat("Hi", "Kim"));
    CHECK(viewer.next<event::ChatReceived>().sender == "Kim");

    server.permit(Feature::None);
    CHECK_FALSE(viewer.next<event::ChatChanged>().available);
    viewer.connection.sendChat("again");
    CHECK_FALSE(viewer.next<event::ChatSent>().sent);
}

TEST_CASE("The user can refuse the chat") {
    SolidVncServer server({64, 48}, Feature::Chat);
    ViewerOptions options;
    options.chat = false;
    TestViewer viewer(server.address(), options);
    viewer.next<event::TrustNeeded>();
    viewer.connection.answerTrust(true);
    viewer.next<event::Connected>();
    viewer.connection.sendChat("Hello");
    CHECK_FALSE(viewer.next<event::ChatSent>().sent);
}

TEST_CASE("A server cannot fill the memory with chat messages") {
    SolidVncServer server({64, 48}, Feature::Chat);
    TestViewer viewer(server.address());
    viewer.next<event::TrustNeeded>();
    viewer.connection.answerTrust(true);
    viewer.next<event::ChatChanged>();
    // The server refuses messages while its own queue is full.
    int sent = 0;
    for (int attempt = 0; attempt < 20000 && sent < 1000; ++attempt) {
        if (server.sendChat("message")) ++sent;
        else std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE(sent == 1000);
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    CHECK(viewer.connection.takeEvents().size() <= 110);
}
