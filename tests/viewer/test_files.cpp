// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include "solidvnc/base/files.h"
#include "solidvnc_server.h"
#include "temporary_directory.h"
#include "test_viewer.h"
#include "viewer/transfer_list.h"

using namespace solidvnc;
using namespace solidvnc::viewer;
using solidvnc::test::SolidVncServer;
using solidvnc::test::TemporaryDirectory;
using solidvnc::test::TestViewer;

namespace {

constexpr Feature kFiles = Feature::FilesToServer | Feature::FilesToClient;

/** A server and a viewer, each with its directory. */
struct Computers {
    TemporaryDirectory files{"files"};
    TemporaryDirectory serverDirectory{"server"};
    TemporaryDirectory viewerDirectory{"viewer"};
    SolidVncServer server{{64, 48}, kFiles, serverDirectory.path};
    TestViewer viewer;

    /**
     * Connect the viewer.
     * @param options  The settings.
     */
    explicit Computers(const ViewerOptions& options = {}) : viewer(server.address(), options, viewerDirectory.path) {
        writeFile(files.file("a.txt"), "first");
        writeFile(files.file("b.txt"), "second");
        viewer.next<event::TrustNeeded>();
        viewer.connection.answerTrust(true);
    }

    /**
     * Wait for a number of transfers that have the same step.
     * @param count  The number.
     * @param step   The step.
     */
    std::vector<FileTransfer> waitFor(std::size_t count, TransferStep step) {
        while (true) {
            auto list = viewer.connection.transfers();
            const auto matches = [step](const FileTransfer& item) { return item.step == step; };
            if (list.size() == count && std::ranges::all_of(list, matches)) return list;
            viewer.next<event::TransfersChanged>();
        }
    }
};

}  // namespace

TEST_CASE("The viewer sends a folder to a SolidVNC server") {
    Computers test;
    CHECK(test.viewer.next<event::FilesChanged>().canSend);
    test.viewer.connection.sendFiles({test.files.path});
    test.waitFor(2, TransferStep::Done);
    CHECK(readFile(joinPath(test.serverDirectory.file("files"), "a.txt")) == "first");
    CHECK(readFile(joinPath(test.serverDirectory.file("files"), "b.txt")) == "second");
    test.viewer.connection.clearTransfers();
    test.waitFor(0, TransferStep::Done);
    test.server.permit(Feature::None);
    CHECK_FALSE(test.viewer.next<event::FilesChanged>().canSend);
}

TEST_CASE("The viewer receives only the files that the user accepts") {
    Computers test;
    test.server.sendFiles(test.files.file("a.txt"));
    const auto offered = test.waitFor(1, TransferStep::Question);
    CHECK(offered[0].name == "a.txt");
    CHECK(listDirectory(test.viewerDirectory.path).empty());

    SUBCASE("Refuse") {
        test.viewer.connection.stopFile(offered[0].number);
        test.waitFor(1, TransferStep::Stopped);
        CHECK(listDirectory(test.viewerDirectory.path).empty());
    }
    SUBCASE("Accept one file") {
        test.viewer.connection.acceptFile(offered[0].number);
        test.waitFor(1, TransferStep::Done);
        CHECK(readFile(test.viewerDirectory.file("a.txt")) == "first");
    }
    SUBCASE("Accept all files") {
        test.viewer.connection.acceptAllFiles();
        test.server.sendFiles(test.files.file("b.txt"));
        test.waitFor(2, TransferStep::Done);
        CHECK(readFile(test.viewerDirectory.file("b.txt")) == "second");
    }
}

TEST_CASE("The user can switch off the files") {
    ViewerOptions options;
    options.files = false;
    Computers test(options);
    test.viewer.next<event::Connected>();
    test.viewer.connection.sendFiles({test.files.path});
    CHECK(test.viewer.connection.transfers().empty());
}

TEST_CASE("The list tells the condition of a transfer") {
    FileTransfer item;
    item.step = TransferStep::Question;
    item.size = 999;
    CHECK(transferStatus(item) == "Accept it? 999 bytes");
    item.size = 999960;
    CHECK(transferStatus(item) == "Accept it? 1.0 MB");
    item.step = TransferStep::Active;
    item.size = 20'000'000'000;
    item.position = 9'999'999'999;
    CHECK(transferStatus(item) == "49% of 20.0 GB");
    item.size = item.position = 0;
    CHECK(transferStatus(item) == "100% of 0 bytes");
    item.step = TransferStep::Done;
    CHECK(transferStatus(item) == "Saved");
    item.step = TransferStep::Stopped;
    item.reason = FileStop::DiskFull;
    CHECK(transferStatus(item) == "The disk is full");
    CHECK_FALSE(isPending(item));
}

TEST_CASE("The list does not show all waiting files of a large folder") {
    std::vector<FileTransfer> transfers(5000);
    for (FileTransfer& item : transfers) item.step = TransferStep::Waiting;
    transfers.front().step = transfers.back().step = TransferStep::Done;
    CHECK(transferSummary(transfers) == "Complete files: 2 of 5000");
    const auto shown = shownTransfers(std::move(transfers));
    CHECK(shown.size() == kMaxShownWaiting + 2);
    CHECK(shown.back().step == TransferStep::Done);
    CHECK(transferSummary({}) == "There are no files.");
}
