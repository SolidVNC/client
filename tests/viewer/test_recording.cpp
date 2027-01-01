// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <string>
#include <thread>

#include "fake_server.h"
#include "local_server.h"
#include "solidvnc/base/disk_file.h"
#include "solidvnc/base/files.h"
#include "solidvnc_server.h"
#include "temporary_directory.h"
#include "test_viewer.h"
#include "viewer/command_line.h"
#include "viewer/text_lines.h"

using namespace solidvnc;
using namespace solidvnc::viewer;
using event::RecordingStep;
using solidvnc::test::LocalServer;
using solidvnc::test::ServerScript;
using solidvnc::test::SolidVncServer;
using solidvnc::test::TemporaryDirectory;
using solidvnc::test::TestViewer;

namespace {

constexpr Pixel kRed = 0xC02010;
constexpr Pixel kBlue = 0x1030D0;

/**
 * Wait until the picture of a viewer has one color.
 * @param viewer  The viewer.
 * @param color   The color.
 * @return False if this did not occur in 20 seconds.
 */
bool waitForColor(TestViewer& viewer, Pixel color) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (std::chrono::steady_clock::now() < end) {
        const bool good = viewer.connection.picture().read([color](const Framebuffer& picture) {
            return picture.size().width > 0 && (picture.row(picture.size().height - 1)[0] & 0xFFFFFF) == color;
        });
        if (good) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}

/** A server that permits a recording, and a viewer with a connection to it. */
struct Computers {
    TemporaryDirectory directory{"recording"};
    std::string path = directory.file("test.svr");
    SolidVncServer server;
    TestViewer viewer;

    /**
     * Connect the viewer.
     * @param features  The functions that the server permits.
     */
    explicit Computers(Feature features = Feature::Recording | Feature::Chat)
        : server({64, 48}, features), viewer(server.address()) {
        viewer.next<event::TrustNeeded>();
        viewer.connection.answerTrust(true);
        viewer.next<event::Connected>();
        server.fill(kRed);
        REQUIRE(waitForColor(viewer, kRed));
    }

    /**
     * Start a recording.
     * @return The result.
     */
    RecordingStep start() {
        viewer.connection.startRecording(path, false);
        return viewer.next<event::RecordingChanged>().step;
    }
};

TEST_CASE("A new recording gets a correct file name") {
    std::tm time{};
    time.tm_year = 127;
    time.tm_mday = 31;
    time.tm_hour = 9;
    time.tm_min = 5;
#ifdef __MSDOS__
    CHECK(recordingName("Office", time) == "31-0905.svr");
#elif defined(macintosh)
    CHECK(recordingName("The office", time) == "The office 2027-01-31 09.05.svr");
    CHECK(recordingName("The offices", time) == "The office 2027-01-31 09.05.svr");
#else
    CHECK(recordingName("Office", time) == "Office 2027-01-31 09.05.svr");
    CHECK(recordingName("a/b\\c:d\n", time) == "a_b_c_d_ 2027-01-31 09.05.svr");
    // A long name ends before the character that is not complete.
    CHECK(recordingName(std::string(59, 'x') + "\xC3\xA9", time) == std::string(59, 'x') + " 2027-01-31 09.05.svr");
#endif
}

TEST_CASE("The player shows its time") {
    CHECK(timeText(0) == "0:00");
    CHECK(timeText(125999) == "2:05");
    CHECK(timeText(3725000) == "1:02:05");
}

}  // namespace

TEST_CASE("The viewer records a session, and plays the recording") {
    Computers test;
    REQUIRE(test.start() == RecordingStep::Started);
    CHECK(test.server.waitForRecording(true));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    test.server.fill(kBlue);
    REQUIRE(waitForColor(test.viewer, kBlue));
    test.viewer.connection.sendChat("Hello");
    CHECK(test.viewer.next<event::ChatReceived>().text == "Answer: Hello");
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    test.viewer.connection.stopRecording();
    CHECK(test.viewer.next<event::RecordingChanged>().step == RecordingStep::Ended);
    CHECK(test.server.waitForRecording(false));
    CHECK_FALSE(test.viewer.connection.playback());

    CommandLine line(ViewerOptions{});
    line.parse({test.path});
    REQUIRE(line.connection().recording);
    TestViewer player(line.connection());
    player.next<event::Connected>();
    CHECK(player.next<event::NameChanged>().name == "test computer");
    player.connection.setSpeed(4);
    CHECK(waitForColor(player, kBlue));
    CHECK(player.next<event::ChatReceived>().text == "Hello");
    CHECK(player.next<event::ChatReceived>().text == "Answer: Hello");
    player.connection.pause(true);
    player.connection.seek(0);
    CHECK(waitForColor(player, kRed));
    const auto state = player.connection.playback();
    REQUIRE(state);
    CHECK(state->paused);
    CHECK(state->speed == 4);
    CHECK(state->position == 0);
    CHECK(state->duration >= 300);
    player.connection.stop();
    CHECK(player.next<event::Ended>().result.reason == EndReason::Stopped);
}

TEST_CASE("The viewer does not record if the server does not permit it") {
    SUBCASE("At the start") {
        Computers test(Feature::Chat);
        CHECK(test.start() == RecordingStep::NotPermitted);
        CHECK(diskEntry(test.path, true).type == DiskEntryType::None);
    }
    SUBCASE("The server stops the permission during the recording") {
        Computers test;
        REQUIRE(test.start() == RecordingStep::Started);
        test.server.permit(Feature::Chat);
        CHECK(test.viewer.next<event::RecordingChanged>().step == RecordingStep::NotPermitted);
        CHECK(test.viewer.next<event::RecordingChanged>().step == RecordingStep::Ended);
    }
}

TEST_CASE("The user must tell the people at a server that cannot do it") {
    const TemporaryDirectory directory("recording");
    const std::string path = directory.file("test.svr");
    LocalServer server;
    TestViewer viewer(server.address());
    server.accept();
    server.send(ServerScript().handshake({64, 48}, "test computer"));
    viewer.next<event::Connected>();
    viewer.connection.startRecording(path, false);
    CHECK(viewer.next<event::RecordingChanged>().step == RecordingStep::TellPeople);
    CHECK(diskEntry(path, true).type == DiskEntryType::None);
    viewer.connection.startRecording(path, true);
    // There is no picture before the first update.
    const auto result = viewer.next<event::RecordingChanged>();
    CHECK(result.step == RecordingStep::Failed);
    CHECK(result.message == "There is no picture to record.");
}

TEST_CASE("A recording does not replace a file") {
    Computers test;
    writeFile(test.path, "important");
    CHECK(test.start() == RecordingStep::Failed);
    CHECK(test.server.waitForRecording(false));
    CHECK(readFile(test.path) == "important");
}

TEST_CASE("The end of the connection completes the recording") {
    Computers test;
    REQUIRE(test.start() == RecordingStep::Started);
    test.viewer.connection.stop();
    test.viewer.next<event::Ended>();
    TestViewer player(SavedConnection{.address = test.path, .options = {}, .recording = true});
    CHECK(waitForColor(player, kRed));
}

TEST_CASE("The viewer tells that the other computer records the session") {
    Computers test;
    test.server.announceRecording(true);
    CHECK(test.viewer.next<event::OtherRecording>().on);
    test.server.announceRecording(false);
    CHECK_FALSE(test.viewer.next<event::OtherRecording>().on);
}

TEST_CASE("Only the user can open a recording, and not a connection file") {
    CHECK(isRecording("C:\\a\\Office.SVR"));
    CHECK_FALSE(isRecording("office-pc"));
    CHECK_FALSE(parseConnection("address = //server/evil.svr\n").recording);
    TestViewer missing(SavedConnection{.address = "no-such-file.svr", .options = {}, .recording = true});
    CHECK(missing.next<event::Ended>().result.reason == EndReason::InternalError);
}
