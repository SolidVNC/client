// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <string>

#include "gateway_computer.h"
#include "solidvnc/base/files.h"
#include "solidvnc_server.h"
#include "temporary_file.h"
#include "test_viewer.h"
#include "viewer/server_link.h"

using namespace solidvnc;
using namespace solidvnc::test;
using namespace solidvnc::viewer;

namespace {

/** A SolidVNC server that a viewer can reach only with a code. */
struct HiddenServer {
    GatewayComputer computer{"key"};
    SolidVncServer server{{64, 48}, Feature::Chat, ".", {.connections = 2, .accept = [this] { return computer.accept(); }}};

    ~HiddenServer() { computer.stop(); }

    /**
     * Get the parts for a viewer.
     * @param key  The access key.
     */
    LocalParts parts(const std::string& key = "key") const {
        return {.downloads = ".", .printer = TestViewer::noPrinter, .gateway = {computer.gateway().address, key}};
    }
};

/**
 * Accept the gateway, and then the computer.
 * @param viewer  The viewer.
 * @param server  The server.
 */
void acceptBoth(TestViewer& viewer, const HiddenServer& server) {
    const auto gateway = viewer.next<event::TrustNeeded>();
    CHECK(gateway.question == TrustQuestion::New);
    CHECK(gateway.gateway == server.computer.gateway().address);
    CHECK_FALSE(gateway.identity.catchphrase.empty());
    viewer.connection.answerTrust(true);
    const auto computer = viewer.next<event::TrustNeeded>();
    CHECK(computer.gateway.empty());
    CHECK(computer.identity.fingerprint != gateway.identity.fingerprint);
    viewer.connection.answerTrust(true);
}

}  // namespace

TEST_CASE("A code is an address") {
    const ServerAddress once{Protocol::Code, {"123456789", 0}};
    const ServerAddress always{Protocol::Code, {"abcdefgh234567ab", 0}};
    for (const char* text : {"123-456-789", " 123 456 789 ", "123456789"}) CHECK(parseServerAddress(text) == once);
    for (const char* text : {"abcd-efgh-2345-67ab", "ABCD EFGH 2345 67AB"}) CHECK(parseServerAddress(text) == always);
    CHECK(formatServerAddress(once) == "123-456-789");
    CHECK(parseServerAddress(formatServerAddress(always)) == always);
    CHECK(hasOneTimeCode(once));
    CHECK_FALSE(hasOneTimeCode(always));
    CHECK_FALSE(hasOneTimeCode(parseServerAddress("office-pc")));
}

TEST_CASE("The name of a computer is not a code") {
    for (const char* text : {"accountingserver", "accounting-server", "12345678", "192.168.100.200", "123-456-789:1"}) {
        CAPTURE(text);
        CHECK(parseServerAddress(text).protocol == Protocol::Vnc);
    }
    // A link has no codes, because a web page must not use the gateway of the user.
    for (const char* link : {"vnc://123-456-789", "vnc://abcd-efgh-2345-67ab"}) {
        const ServerAddress address = parseLink(link);
        CHECK(address.protocol == Protocol::Vnc);
        CHECK(parseServerAddress(formatServerAddress(address)) == address);
    }
}

TEST_CASE("The gateway stays on the disk") {
    const TemporaryFile file("./gateway.txt");
    const GatewaySettings gateway{"gateway.example::5991", "a = key"};
    SettingsStore(".").setGateway(gateway);
    CHECK(SettingsStore(".").gateway() == gateway);
    SettingsStore(".").setGateway({});
    CHECK(SettingsStore(".").gateway() == GatewaySettings{});
    writeFile(file.path, "damaged");
    CHECK(SettingsStore(".").gateway() == GatewaySettings{});
    CHECK(parseGatewayAddress(" gateway.example ") == Endpoint{"gateway.example", 5990});
}

TEST_CASE("A code without a gateway gives a message") {
    CHECK_THROWS_WITH_AS(TestViewer("123-456-789"), doctest::Contains("needs a gateway"), std::invalid_argument);
}

TEST_CASE("The viewer connects with a one-time code") {
    HiddenServer server;
    const SavedConnection target{server.computer.oneTimeCode(), {}};
    TestViewer viewer(target, server.parts());
    acceptBoth(viewer, server);
    viewer.next<event::Connected>();
    CHECK(viewer.connection.path() == p2p::DirectPath::Local);
    viewer.nextDamage();
    viewer.connection.sendChat("Hello");
    CHECK(viewer.next<event::ChatReceived>().text == "Answer: Hello");

    // The code is used now. The gateway is known, and thus gives no question.
    TestViewer second(target, server.parts());
    CHECK(second.next<event::Ended>().result.reason != EndReason::Stopped);
}

TEST_CASE("The viewer remembers a computer with a permanent code") {
    HiddenServer server;
    const SavedConnection target{GatewayComputer::permanentCode(), {}};
    std::string known;
    {
        TestViewer viewer(target, server.parts());
        acceptBoth(viewer, server);
        viewer.next<event::Connected>();
        known = *readFile("known-servers-of-the-test.txt");
    }
    CHECK(known.find("abcdefgh234567ab") != std::string::npos);
    writeFile("known-servers-of-the-test.txt", known);
    TestViewer viewer(target, server.parts());
    viewer.next<event::Connected>();  // A question stops the viewer before this event.
}

TEST_CASE("The user can refuse a gateway") {
    HiddenServer server;
    TestViewer viewer({GatewayComputer::permanentCode(), {}}, server.parts());
    viewer.next<event::TrustNeeded>();
    viewer.connection.answerTrust(false);
    CHECK(viewer.next<event::Ended>().result.reason == EndReason::Cancelled);
    CHECK_FALSE(readFile("known-servers-of-the-test.txt"));
}

TEST_CASE("A wrong access key gives a message") {
    HiddenServer server;
    TestViewer viewer({GatewayComputer::permanentCode(), {}}, server.parts("wrong"));
    viewer.accept();
    CHECK(viewer.next<event::Ended>().result.message.find("key") != std::string::npos);
}

TEST_CASE("The user can stop while the gateway does not answer") {
    HiddenServer server;
    TcpListener silent({"127.0.0.1", 0});
    LocalParts parts = server.parts();
    parts.gateway.address = "127.0.0.1::" + std::to_string(silent.port());
    TestViewer viewer({GatewayComputer::permanentCode(), {}}, std::move(parts));
    const auto client = silent.accept();
    viewer.connection.stop();
    CHECK(viewer.next<event::Ended>().result.reason == EndReason::Stopped);
}
