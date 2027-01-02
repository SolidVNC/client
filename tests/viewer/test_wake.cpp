// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <chrono>
#include <string>
#include <vector>

#include "solidvnc/base/files.h"
#include "solidvnc/base/tcp_listener.h"
#include "solidvnc_server.h"
#include "temporary_file.h"
#include "test_viewer.h"
#include "viewer/command_line.h"
#include "viewer/server_address.h"
#include "viewer/wake_list.h"

using namespace solidvnc;
using namespace solidvnc::viewer;
using solidvnc::test::SolidVncServer;
using solidvnc::test::TestViewer;

namespace {

// The address is for local use only, thus no real computer starts.
const NetworkCard kCard{{2, 0, 0, 0, 0, 1}, {127, 255, 255, 255}};
const NetworkCard kOtherCard{{2, 0, 0, 0, 0, 2}};

/** Get a port that no program uses. */
std::uint16_t freePort() { return TcpListener({"127.0.0.1", 0}).port(); }

/**
 * Start to connect to this computer.
 * @param port  The port.
 * @param file  The wake list.
 * @param wake  True to start the computer first.
 * @param time  The maximum time until the computer is on.
 */
std::unique_ptr<TestViewer> connect(std::uint16_t port, const std::string& file, bool wake,
                                    std::chrono::milliseconds time = std::chrono::minutes(1)) {
    SavedConnection target{"127.0.0.1::" + std::to_string(port), {}};
    target.wake = wake;
    LocalParts parts{.downloads = ".", .printer = TestViewer::noPrinter, .wakeList = file, .wakeTime = time};
    return std::make_unique<TestViewer>(target, std::move(parts));
}

}  // namespace

TEST_CASE("The wake list keeps the cards of each computer") {
    const TemporaryFile file("test-wake-list.txt");
    const Endpoint office{"Office-PC", 5900};
    const Endpoint home{"fe80::1", 5901};
    const WakeList list(file.path);
    CHECK(list.cards(office).empty());
    list.remember(office, {});
    CHECK_FALSE(readFile(file.path));

    list.remember(office, {kCard, kOtherCard});
    list.remember(home, {kOtherCard});
    CHECK(list.cards({"office-pc", 5900}) == std::vector{kCard, kOtherCard});
    CHECK(list.cards(home) == std::vector{kOtherCard});
    CHECK(list.cards({"office-pc", 5901}).empty());

    list.remember(office, {});
    CHECK(list.cards(office).empty());
    CHECK(list.cards(home) == std::vector{kOtherCard});
}

TEST_CASE("The wake list ignores damaged lines") {
    const TemporaryFile file("test-wake-list.txt");
    std::string many = "many::5900 = " + formatNetworkCard(kCard);
    for (int i = 0; i < 100; ++i) many += "," + formatNetworkCard(kCard);
    writeFile(file.path, "no equals sign\npc::5900 = wrong, " + formatNetworkCard(kCard) + "\nbad::5900 = x\n" + many);
    const WakeList list(file.path);
    CHECK(list.cards({"pc", 5900}) == std::vector{kCard});
    CHECK(list.cards({"bad", 5900}).empty());
    CHECK(list.cards({"many", 5900}).size() == kMaxNetworkCards);
}

TEST_CASE("Only the command line can start a computer, and no connection file") {
    CommandLine line{ViewerOptions{}};
    line.parse({"--wake", "office-pc"});
    CHECK(line.connection().wake);
    CHECK_FALSE(parseConnection("address = office-pc\nwake = yes\n").wake);
}

TEST_CASE("A server tells its cards, and an empty list removes them") {
    const TemporaryFile file("test-wake-list.txt");
    const auto cardsAfter = [&](std::vector<NetworkCard> cards) {
        test::SignInRules rules;
        rules.cards = std::move(cards);
        SolidVncServer server({64, 48}, Feature::Chat, ".", rules);
        const Endpoint address = parseServerAddress(server.address()).endpoint;
        if (rules.cards.empty()) WakeList(file.path).remember(address, {kOtherCard});
        const auto viewer = connect(address.port, file.path, false);
        viewer->accept();
        // The answer of the server comes after the list.
        while (!viewer->next<event::ChatChanged>().available) {
        }
        viewer->connection.sendChat("Hello");
        viewer->next<event::ChatReceived>();
        return WakeList(file.path).cards(address);
    };
    CHECK(cardsAfter({kCard}) == std::vector{kCard});
    CHECK(cardsAfter({}).empty());
}

TEST_CASE("After a failure, the viewer tells if it can start the computer") {
    const TemporaryFile file("test-wake-list.txt");
    const std::uint16_t port = freePort();
    CHECK_FALSE(connect(port, file.path, false)->next<event::Ended>().canWake);
    WakeList(file.path).remember({"127.0.0.1", port}, {kCard});
    const auto ended = connect(port, file.path, false)->next<event::Ended>();
    CHECK(ended.canWake);
    CHECK(ended.result.reason == EndReason::NetworkError);
}

TEST_CASE("The viewer tries again until the computer is on") {
    const TemporaryFile file("test-wake-list.txt");
    const std::uint16_t port = freePort();
    WakeList(file.path).remember({"127.0.0.1", port}, {kCard});
    const auto viewer = connect(port, file.path, true);
    viewer->next<event::Waking>();
    TcpListener computer({"127.0.0.1", port});
    CHECK(computer.accept() != nullptr);
}

TEST_CASE("The viewer stops if the computer does not start") {
    const TemporaryFile file("test-wake-list.txt");
    const std::uint16_t port = freePort();
    SUBCASE("The cards are not known") {
        const auto ended = connect(port, file.path, true)->next<event::Ended>();
        CHECK_FALSE(ended.canWake);
        CHECK(ended.result.reason == EndReason::NetworkError);
    }
    WakeList(file.path).remember({"127.0.0.1", port}, {kCard});
    SUBCASE("The time is at its end") {
        const auto viewer = connect(port, file.path, true, std::chrono::milliseconds(1));
        viewer->next<event::Waking>();
        CHECK(viewer->next<event::Ended>().canWake);
    }
    SUBCASE("The user stops it") {
        const auto viewer = connect(port, file.path, true);
        viewer->next<event::Waking>();
        viewer->connection.stop();
        CHECK(viewer->next<event::Ended>().result.reason == EndReason::Stopped);
    }
}
