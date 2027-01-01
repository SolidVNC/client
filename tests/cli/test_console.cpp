// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <zlib.h>

#include <string>

#include "cli/actions.h"
#include "cli/console.h"
#include "cli/console_viewer.h"
#include "cli/png.h"
#include "screens.h"
#include "solidvnc/base/disk_file.h"
#include "solidvnc/base/files.h"
#include "solidvnc_server.h"
#include "temporary_directory.h"
#include "viewer/unicode.h"

using namespace solidvnc;
using namespace solidvnc::viewer;

namespace {

/**
 * Read a big-endian number.
 * @param data  The data.
 * @param at    The position.
 */
std::uint32_t number(const std::string& data, std::size_t at) {
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < 4; ++i) value = value << 8 | static_cast<unsigned char>(data[at + i]);
    return value;
}

}  // namespace

TEST_CASE("encodePng makes a file with the same pixels") {
    const Size size{53, 31};
    const Framebuffer picture = test::photoScreen(size);
    const std::string file = encodePng(picture);
    REQUIRE(file.substr(0, 8) == "\x89PNG\r\n\x1A\n");
    std::string packed;
    std::string types;
    for (std::size_t at = 8; at < file.size(); at += number(file, at) + 12) {
        const std::uint32_t length = number(file, at);
        const std::string type = file.substr(at + 4, 4);
        types += type;
        if (type == "IHDR") CHECK(number(file, at + 8) == 53);
        if (type == "IHDR") CHECK(number(file, at + 12) == 31);
        if (type == "IDAT") packed += file.substr(at + 8, length);
        const auto* data = reinterpret_cast<const Bytef*>(file.data() + at + 4);
        CHECK(number(file, at + 8 + length) == crc32(0, data, length + 4));
    }
    CHECK(types == "IHDRIDATIEND");

    std::string raw(static_cast<std::size_t>(size.height * (size.width * 3 + 1)), '\0');
    z_stream stream{};
    REQUIRE(inflateInit(&stream) == Z_OK);
    stream.next_in = reinterpret_cast<Bytef*>(packed.data());
    stream.avail_in = static_cast<uInt>(packed.size());
    stream.next_out = reinterpret_cast<Bytef*>(raw.data());
    stream.avail_out = static_cast<uInt>(raw.size());
    CHECK(inflate(&stream, Z_FINISH) == Z_STREAM_END);
    inflateEnd(&stream);
    REQUIRE(stream.total_out == raw.size());
    bool same = true;
    std::size_t at = 0;
    for (int y = 0; y < size.height; ++y) {
        same = same && raw[at++] == 0;
        for (int x = 0; x < size.width; ++x, at += 3) {
            const Pixel pixel = static_cast<Pixel>(static_cast<unsigned char>(raw[at])) << 16 |
                                static_cast<Pixel>(static_cast<unsigned char>(raw[at + 1])) << 8 |
                                static_cast<unsigned char>(raw[at + 2]);
            same = same && pixel == (picture.row(y)[x] & 0xFFFFFF);
        }
    }
    CHECK(same);
}

TEST_CASE("Text from the server cannot operate the terminal") {
    CHECK(printable("Office \xC3\xA9\t1\n") == "Office \xC3\xA9\t1\n");
    CHECK(printable("a\x1B]0;b\x07") == "a?]0;b?");
    // U+009B starts a command, the same as ESC and [.
    CHECK(printable("a\xC2\x9B" "2J") == "a?2J");
    CHECK(printable("a\x9B" "2J").find('\x9B') == std::string::npos);
}

TEST_CASE("The command line keeps the steps") {
    ConsoleCommandLine line(ViewerOptions{});
    line.parse({"pc", "--type", "abc", "--key=ctrl+c", "--click", "10,20", "--timeout=5", "--accept-new"});
    CHECK(line.actions().size() == 3);
    CHECK(line.timeout() == std::chrono::seconds(5));
    CHECK(line.acceptNew());
}

TEST_CASE("The command line refuses wrong steps before it connects") {
    for (const char* wrong : {"--key=hyper", "--click=10", "--click=a,b", "--wait=-5", "--timeout=x", "--type"}) {
        CAPTURE(wrong);
        ConsoleCommandLine line(ViewerOptions{});
        CHECK_THROWS_AS(line.parse({"pc", wrong}), OptionError);
    }
}

TEST_CASE("The program sends and saves files") {
    const test::TemporaryDirectory settings("settings");
    const test::TemporaryDirectory files("files");
    const test::TemporaryDirectory serverDirectory("server");
    const test::TemporaryDirectory downloads("downloads");
    writeFile(files.file("a.txt"), "first");
    writeFile(files.file("b.txt"), "second");
    test::SolidVncServer server({64, 48}, Feature::FilesToServer | Feature::FilesToClient, serverDirectory.path);
    ConsoleViewer viewer({server.address(), {}}, ServerTrust(settings.file("known.txt")), std::chrono::seconds(20),
                         true, downloads.path);
    viewer.waitForPicture();
    viewer.sendFiles(files.path);
    CHECK(readFile(joinPath(serverDirectory.file("files"), "a.txt")) == "first");
    CHECK(readFile(joinPath(serverDirectory.file("files"), "b.txt")) == "second");
    // The second step must not use the result of the first one.
    viewer.sendFiles(files.file("a.txt"));
    CHECK(readFile(serverDirectory.file("a.txt")) == "first");
    CHECK_THROWS(viewer.sendFiles(files.file("none.txt")));

    server.sendFiles(files.file("b.txt"));
    while (diskEntry(downloads.file("b.txt"), true).type != DiskEntryType::File) {
        viewer.wait(std::chrono::milliseconds(50));
    }
    CHECK(readFile(downloads.file("b.txt")) == "second");
    viewer.close();
}
