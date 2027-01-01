// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "solidvnc/base/files.h"
#include "temporary_file.h"
#include "viewer/command_line.h"
#include "viewer/server_address.h"
#include "viewer/server_trust.h"
#include "viewer/unicode.h"

using namespace solidvnc;
using namespace solidvnc::viewer;

namespace {

/**
 * Read a command line.
 * @param arguments  The arguments.
 * @param defaults   The saved settings.
 */
SavedConnection parse(const std::vector<std::string>& arguments, const ViewerOptions& defaults = {}) {
    CommandLine line(defaults);
    line.parse(arguments);
    return line.connection();
}

}  // namespace

TEST_CASE("Unicode text changes to wide text and back") {
    const std::string text = "A\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80";  // A, e acute, euro, emoji
    CHECK(wideToUtf8(utf8ToWide(text)) == text);
    CHECK(utf8ToWide(text).size() == (sizeof(wchar_t) == 2 ? 5 : 4));
}

TEST_CASE("Wrong UTF-8 gives the replacement character") {
    const std::string replacement = "\xEF\xBF\xBD";
    CHECK(wideToUtf8(utf8ToWide("a\xFF" "b")) == "a" + replacement + "b");
    CHECK(wideToUtf8(utf8ToWide("\xE2\x82")).substr(0, 3) == replacement);
    CHECK(wideToUtf8(utf8ToWide("\xC0\xAF")).find('/') == std::string::npos);
}

TEST_CASE("A file keeps its contents") {
    const TemporaryFile file("test-\xC3\xA9.txt");
    CHECK_FALSE(readFile(file.path));
    writeFile(file.path, "one");
    writeFile(file.path, std::string("t\0wo\n", 5));
    REQUIRE(readFile(file.path));
    CHECK(*readFile(file.path) == std::string("t\0wo\n", 5));
    CHECK_THROWS_AS(writeFile("no-such-directory/file", "x"), std::runtime_error);
}

TEST_CASE("Each option has a text form") {
    for (const OptionInfo& info : optionTable()) {
        CAPTURE(info.name);
        CHECK(findOption(info.name) == &info);
        for (const std::string& value : optionValues(info)) {
            ViewerOptions options;
            setOption(options, info, value);
            CHECK(getOption(options, info) == value);
        }
        ViewerOptions options;
        CHECK_THROWS_AS(setOption(options, info, "wrong"), OptionError);
        CHECK(options == ViewerOptions{});
    }
    CHECK(findOption("no-such-option") == nullptr);
}

TEST_CASE("A connection file keeps the connection") {
    SavedConnection connection{"office-pc:1", {}};
    connection.options.viewOnly = true;
    connection.options.scaling = ScaleMode::Resize;
    connection.options.encoding = "zrle";
    CHECK(parseConnection(formatConnection(connection)) == connection);
}

TEST_CASE("A connection file can have a name and a group") {
    const SavedConnection connection{"office-pc:1", {}, "Office", "Work"};
    CHECK(parseConnection(formatConnection(connection)) == connection);
    const ViewerOptions usual;
    CHECK(formatConnection(connection, &usual) == "name = Office\ngroup = Work\naddress = office-pc:1\n");
}

TEST_CASE("A person can write a connection file") {
    const auto connection = parseConnection(
        "\xEF\xBB\xBF# My computer\r\n\r\n  address =  [fe80::1]:2 \r\nview-only=yes\r\nnew-option = 5");
    CHECK(connection.address == "[fe80::1]:2");
    CHECK(connection.options.viewOnly);
}

TEST_CASE("An error in a connection file has the line number") {
    CHECK_THROWS_WITH_AS(parseConnection("address = a\nshared = maybe"),
                         doctest::Contains("Line 2: The option shared"), OptionError);
    CHECK_THROWS_WITH_AS(parseConnection("nothing"), doctest::Contains("Line 1"), OptionError);
}

TEST_CASE("The file name shows a connection file") {
    CHECK(isConnectionFile("office.solidvnc"));
    CHECK(isConnectionFile("C:\\DATA\\OFFICE.SOLIDVNC"));
    CHECK_FALSE(isConnectionFile(".solidvnc"));
    CHECK_FALSE(isConnectionFile("solidvnc"));
}

TEST_CASE("The settings and the last computers stay on the disk") {
    const TemporaryFile settings("./settings.txt");
    const TemporaryFile recent("./recent.txt");
    ViewerOptions options;
    options.require256Bit = true;
    {
        SettingsStore store(".");
        CHECK(store.defaults() == ViewerOptions{});
        store.setDefaults(options);
        for (int i = 0; i < 12; ++i) store.addRecent("pc" + std::to_string(i));
        store.addRecent("pc5");
    }
    SettingsStore store(".");
    CHECK(store.defaults() == options);
    REQUIRE(store.recent().size() == SettingsStore::kMaxRecent);
    CHECK(store.recent()[0] == "pc5");
    CHECK(store.recent()[1] == "pc11");
    CHECK(store.recent().back() == "pc2");
    store.clearRecent();
    CHECK(SettingsStore(".").recent().empty());

    writeFile(settings.path, "shared = broken");
    CHECK(SettingsStore(".").defaults() == ViewerOptions{});
}

TEST_CASE("The command line has a computer and options") {
    const auto connection = parse({"--view-only", "office-pc:1", "--scaling", "actual", "--shared=no"});
    CHECK(connection.address == "office-pc:1");
    CHECK(connection.options.viewOnly);
    CHECK(connection.options.scaling == ScaleMode::Actual);
    CHECK_FALSE(connection.options.shared);
}

TEST_CASE("The command line wins over the file, and the file over the saved settings") {
    const TemporaryFile file("test.solidvnc");
    writeFile(file.path, "address = pc\nview-only = no\nscaling = actual\n");
    ViewerOptions saved;
    saved.viewOnly = true;
    saved.clipboard = false;
    const auto connection = parse({"--scaling=resize", file.path}, saved);
    CHECK(connection.address == "pc");
    CHECK_FALSE(connection.options.viewOnly);
    CHECK_FALSE(connection.options.clipboard);
    CHECK(connection.options.scaling == ScaleMode::Resize);
}

TEST_CASE("A connection file cannot make the encryption weaker") {
    const TemporaryFile file("test.solidvnc");
    writeFile(file.path, "address = pc\nrequire-256-bit = no\n");
    ViewerOptions saved;
    CHECK_FALSE(parse({file.path}, saved).options.require256Bit);
    saved.require256Bit = true;
    CHECK(parse({file.path}, saved).options.require256Bit);
    // The user can, on the command line.
    CHECK_FALSE(parse({file.path, "--require-256-bit=no"}, saved).options.require256Bit);
}

TEST_CASE("The command line refuses wrong arguments") {
    for (const std::vector<std::string>& arguments : std::vector<std::vector<std::string>>{
             {"--no-such-option"}, {"--scaling"}, {"--scaling=big"}, {"pc1", "pc2"}, {"none.solidvnc"}}) {
        CAPTURE(arguments[0]);
        CHECK_THROWS_AS(parse(arguments), OptionError);
    }
    for (const OptionInfo& info : optionTable()) {
        CHECK(CommandLine::optionHelp().find(info.name) != std::string::npos);
    }
}

TEST_CASE("ServerTrust asks only when it is necessary") {
    const TemporaryFile file("test-servers.txt");
    const Endpoint server{"Office-PC", 5901};
    constexpr std::size_t kLength = 95;  // The text of a SHA-256 value
    const ServerIdentity first{std::string(kLength, 'A'), "one two", "office"};
    const ServerIdentity second{std::string(kLength, 'B'), "three four", "office"};

    ServerTrust trust(file.path);
    CHECK_FALSE(trust.examine(server, nullptr));
    CHECK(trust.examine(server, &first) == TrustQuestion::New);
    trust.accept(server, first);

    const ServerTrust again(file.path);
    CHECK_FALSE(again.examine(server, &first));
    CHECK_FALSE(again.examine({"office-pc", 5901}, &first));
    CHECK(again.examine(server, &second) == TrustQuestion::Changed);
    CHECK(again.examine(server, nullptr) == TrustQuestion::Missing);
    CHECK(again.examine({"office-pc", 5902}, &first) == TrustQuestion::New);

    // Two windows can be open at the same time. Keep the computers of both.
    ServerTrust other(file.path);
    trust.accept({"pc1", 5900}, first);
    other.accept({"pc2", 5900}, second);
    CHECK_FALSE(ServerTrust(file.path).examine({"pc1", 5900}, &first));

    writeFile(file.path, "damaged");
    CHECK_THROWS_WITH_AS(ServerTrust(file.path), doctest::Contains("test-servers.txt"), std::runtime_error);
}

TEST_CASE("An address selects the protocol") {
    CHECK(parseServerAddress("office-pc:1") == ServerAddress{Protocol::Vnc, {"office-pc", 5901}});
    CHECK(parseServerAddress(" vnc://office-pc ") == ServerAddress{Protocol::Vnc, {"office-pc", 5900}});
    CHECK(parseServerAddress("rdp://office-pc") == ServerAddress{Protocol::Rdp, {"office-pc", 3389}});
    CHECK(parseServerAddress("RDP://[fe80::1]:3390") == ServerAddress{Protocol::Rdp, {"fe80::1", 3390}});
    CHECK(parseServerAddress("ica://office-pc") == ServerAddress{Protocol::Ica, {"office-pc", 1494}});
    CHECK(parseServerAddress("fe80::1:2") == ServerAddress{Protocol::Vnc, {"fe80::1:2", 5900}});
    CHECK_THROWS_WITH_AS(parseServerAddress("http://office-pc"), "An address can start only with vnc://, rdp:// or ica://.",
                         std::invalid_argument);
    CHECK_THROWS_AS(parseServerAddress("rdp://office-pc:x"), std::invalid_argument);
}
