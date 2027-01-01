// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// Print jobs of a SolidVNC server. The printer of these tests keeps the jobs.
#include <doctest/doctest.h>

#include <zlib.h>

#include <algorithm>
#include <cstdlib>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "page_sample.h"
#include "solidvnc/base/files.h"
#include "solidvnc/base/stream.h"
#include "solidvnc_server.h"
#include "temporary_directory.h"
#include "test_viewer.h"
#include "viewer/page_pdf.h"
#include "viewer/print_queue.h"
#include "viewer/transfer_list.h"

using namespace solidvnc;
using namespace solidvnc::viewer;
using solidvnc::test::SolidVncServer;
using solidvnc::test::TemporaryDirectory;
using solidvnc::test::TestViewer;

namespace {

constexpr Feature kPrinting = Feature::Printing | Feature::FilesToClient;

/** The printed documents of a TestPrinter. */
struct Paper {
    struct Document {
        std::string path;
        std::string contents;
        PrintJob job;
    };
    std::mutex mutex;
    std::vector<Document> documents;
};

/** A printer that keeps the documents. */
class TestPrinter final : public PrinterOutput {
public:
    /**
     * Keep the destination.
     * @param paper  Receives the documents. It must exist longer than the printer.
     */
    explicit TestPrinter(Paper& paper) : paper_(paper) {}

    Printer describe() override { return properties(); }

    void print(const std::string& path, const PrintJob& job) override {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        if (job.title == "bad") throw std::runtime_error("There is no paper.");
        const std::scoped_lock lock(paper_.mutex);
        paper_.documents.push_back({path, readFile(path).value_or(""), job});
    }

    /** Get the properties of this printer. */
    static Printer properties() {
        Printer printer;
        printer.name = "Test printer";
        printer.pdf = true;
        printer.twoSides = true;
        printer.paperWidth = 2159;
        printer.paperHeight = 2794;
        return printer;
    }

private:
    Paper& paper_;
};

/** A server with a document, and a viewer with a printer. */
struct Office {
    TemporaryDirectory files{"files"};
    TemporaryDirectory downloads{"viewer"};
    Paper paper;
    SolidVncServer server{{64, 48}, kPrinting, files.path};
    TestViewer viewer;

    /**
     * Connect the viewer.
     * @param options  The settings.
     */
    explicit Office(const ViewerOptions& options = {})
        : viewer(SavedConnection{server.address(), options},
                 {.downloads = downloads.path, .printer = [this] { return std::make_unique<TestPrinter>(paper); }}) {
        writeFile(files.file("document"), "%PDF-1.4 the document");
        viewer.accept();
    }

    /** Wait until the first transfer is complete, and get the list. The list can be later than event::Printed. */
    std::vector<FileTransfer> completeTransfers() {
        while (true) {
            auto list = viewer.connection.transfers();
            if (!list.empty() && list[0].step == TransferStep::Done) return list;
            viewer.next<event::TransfersChanged>();
        }
    }
};

/**
 * Describe a PDF job.
 * @param title  The title.
 */
PrintJob pdfJob(std::string title) { return {.title = std::move(title), .format = PrintFormat::Pdf}; }

/** Writes to a text. */
class TextOutput final : public OutputStream {
public:
    std::string text;
    void write(std::span<const std::uint8_t> data) override { text.append(data.begin(), data.end()); }
};

/**
 * Expand the picture of the first page of a PDF file.
 * @param pdf   The file.
 * @param size  The number of bytes in the picture.
 */
std::vector<std::uint8_t> firstPicture(const std::string& pdf, std::size_t size) {
    const std::size_t start = pdf.find("stream\n") + 7;
    std::vector<std::uint8_t> result(size + 1);
    // The zlib of the core does not have uncompress().
    z_stream state{};
    REQUIRE(inflateInit(&state) == Z_OK);
    state.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(pdf.data() + start));
    state.avail_in = static_cast<uInt>(pdf.find("\nendstream", start) - start);
    state.next_out = result.data();
    state.avail_out = static_cast<uInt>(result.size());
    CHECK(inflate(&state, Z_FINISH) == Z_STREAM_END);
    result.resize(state.total_out);
    inflateEnd(&state);
    return result;
}

}  // namespace

TEST_CASE("The server gets the properties of the printer, and prints on it") {
    Office office;
    CHECK(office.server.waitForPrinter() == TestPrinter::properties());
    PrintJob job = pdfJob("Report\n1");
    job.copies = 3;
    job.sides = PrintSides::TwoLongEdge;
    office.server.print(office.files.file("document"), job);
    const auto printed = office.viewer.next<event::Printed>();
    CHECK(printed.title == "Report\n1");
    CHECK(printed.error == "");
    const std::scoped_lock lock(office.paper.mutex);
    REQUIRE(office.paper.documents.size() == 1);
    const Paper::Document& document = office.paper.documents[0];
    CHECK(document.contents == "%PDF-1.4 the document");
    CHECK(document.job == job);
    CHECK_FALSE(readFile(document.path));  // The queue deleted it.
    CHECK(listDirectory(office.downloads.path).empty());
    const auto transfers = office.completeTransfers();
    REQUIRE(transfers.size() == 1);
    CHECK(transferStatus(transfers[0]) == "Received");
}

TEST_CASE("The user gets a message if the printer does not accept a document") {
    Office office;
    office.server.print(office.files.file("document"), pdfJob("bad"));
    office.server.print(office.files.file("document"), pdfJob("good"));
    std::vector<std::string> errors{office.viewer.next<event::Printed>().error,
                                    office.viewer.next<event::Printed>().error};
    std::ranges::sort(errors);
    CHECK(errors == std::vector<std::string>{"", "There is no paper."});
}

TEST_CASE("Printing operates without the permission for files, and the user can switch it off") {
    ViewerOptions options;
    options.files = false;
    SUBCASE("Without files") {
        Office office(options);
        office.server.print(office.files.file("document"), pdfJob("a"));
        CHECK(office.viewer.next<event::Printed>().error == "");
        office.viewer.connection.sendFiles({office.files.path});
        CHECK(office.completeTransfers().size() == 1);
    }
    SUBCASE("Without printing") {
        options.files = true;
        options.printing = false;
        Office office(options);
        office.server.print(office.files.file("document"), pdfJob("a"));
        office.server.sendFiles(office.files.file("document"));
        // The file comes, but the print job before it does not.
        while (office.viewer.connection.transfers().empty()) office.viewer.next<event::TransfersChanged>();
        const auto transfers = office.viewer.connection.transfers();
        CHECK(transfers.size() == 1);
        CHECK_FALSE(transfers[0].print);
        CHECK(office.paper.documents.empty());
    }
}

TEST_CASE("The queue prints all of its jobs before it ends, and removes its directory") {
    Paper paper;
    std::string directory;
    std::mutex mutex;
    std::condition_variable changed;
    bool ready = false;
    {
        PrintQueue queue([&] { return std::make_unique<TestPrinter>(paper); },
                         {.ready = [&](const Printer&) {
                              const std::scoped_lock lock(mutex);
                              ready = true;
                              changed.notify_all();
                          },
                          .printed = [](const std::string&, const std::string&) {}});
        directory = queue.directory();
        std::unique_lock lock(mutex);
        REQUIRE(changed.wait_for(lock, std::chrono::seconds(20), [&] { return ready; }));
        for (const std::string name : {"1", "2", "3"}) {
            writeFile(joinPath(directory, name), name);
            queue.add(joinPath(directory, name), pdfJob(name));
        }
    }
    REQUIRE(paper.documents.size() == 3);
    CHECK(paper.documents[0].contents == "1");
    CHECK(paper.documents[2].contents == "3");
    CHECK(diskEntry(directory, false).type == DiskEntryType::None);
}

TEST_CASE("Page images become a PDF file with the same pixels") {
    TemporaryDirectory files("files");
    const std::string path = files.file("pages");
    const print::PageFormat format{.width = 90, .height = 40, .dpi = 100, .color = true};
    test::writePageImages(path, 2, format);
    const auto in = openDiskStream(path);
    TextOutput out;
    CHECK(convertToPdf(*in, out) == 2);
    CHECK(out.text.starts_with("%PDF-1.4\n"));
    CHECK(out.text.ends_with("%%EOF\n"));
    CHECK(out.text.find("/Count 2") != std::string::npos);
    CHECK(out.text.find("/MediaBox [0 0 64.80 28.80]") != std::string::npos);
    const auto pixels = firstPicture(out.text, format.rowBytes() * 40);
    REQUIRE(pixels.size() == format.rowBytes() * 40);
    CHECK(pixels[0] == 0xFF);
    const auto* middle = pixels.data() + 20 * format.rowBytes() + 45 * 3;
    CHECK(std::vector(middle, middle + 3) == std::vector<std::uint8_t>{0x20, 0x20, 0xC0});

    // The table at the end has the position of each object.
    const std::size_t table = std::strtoul(out.text.c_str() + out.text.rfind("startxref\n") + 10, nullptr, 10);
    REQUIRE(out.text.substr(table, 7) == "xref\n0 ");
    const std::size_t first = out.text.find("0000000000 65535 f \n", table) + 20;
    for (int i = 1; i <= 10; ++i) {
        const std::size_t line = first + static_cast<std::size_t>(i - 1) * 20;
        const std::size_t position = std::strtoul(out.text.substr(line, 10).c_str(), nullptr, 10);
        CHECK(out.text.substr(position).starts_with(std::to_string(i) + " 0 obj\n"));
    }
}

TEST_CASE("A damaged file does not become a PDF file") {
    TemporaryDirectory files("files");
    test::writePageImages(files.file("pages"), 1);
    const std::string contents = *readFile(files.file("pages"));
    writeFile(files.file("short"), contents.substr(0, contents.size() / 2));
    const auto in = openDiskStream(files.file("short"));
    TextOutput out;
    CHECK_THROWS(convertToPdf(*in, out));
}
