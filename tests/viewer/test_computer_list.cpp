// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "solidvnc/base/files.h"
#include "temporary_file.h"
#include "viewer/command_line.h"
#include "viewer/computer_list.h"
#include "viewer/unicode.h"

using namespace solidvnc;
using namespace solidvnc::viewer;

namespace {

/** A list with four computers, and its file. */
struct Computers {
    TemporaryFile file{"test-computers.txt"};
    ComputerList list{file.path};

    Computers() {
        list.put({"office-pc:1", {}, "Office PC", "Work"});
        list.put({"192.168.1.20", {}, "build server", "work"});
        list.put({"nas.home", {}, "\xC3\x89tag\xC3\xA8re", "Home"});  // Etagere, with accents
        list.put({"laptop", {}, "", ""});
    }

    /**
     * Get the names that a search finds.
     * @param text   The words.
     * @param group  The group, or null.
     */
    std::vector<std::string> names(const std::string& text, const std::string* group = nullptr) const {
        std::vector<std::string> result;
        for (const SavedConnection* computer : list.search(text, group)) result.push_back(computer->name);
        return result;
    }
};

using Names = std::vector<std::string>;

}  // namespace

TEST_CASE("Capital letters and small letters are equal") {
    CHECK(foldCase("Office-PC 1") == "office-pc 1");
    CHECK(foldCase("\xC3\x89\xC3\x97\xC3\x9F") == "\xC3\xA9\xC3\x97\xC3\x9F");  // E acute, multiply, sharp s
    CHECK(foldCase("\xC5\x81\xC5\xBD") == "\xC5\x82\xC5\xBE");                  // L stroke, Z caron
    CHECK(foldCase("\xCE\xA9\xD0\x96\xD0\x81") == "\xCF\x89\xD0\xB6\xD1\x91");  // Omega, Zhe, Yo
}

TEST_CASE("The list of computers stays on the disk") {
    Computers saved;
    SavedConnection computer{"attic", {}, "[Attic] #1", "Home"};
    computer.options.viewOnly = true;
    computer.options.encoding = "zrle";
    saved.list.put(computer);

    ComputerList again(saved.file.path);
    CHECK(again.reload());
    CHECK_FALSE(again.reload());
    CHECK(again.size() == 5);
    REQUIRE(again.find("[attic] #1"));
    CHECK(*again.find("[attic] #1") == computer);
    CHECK(again.find("attic") == nullptr);
    CHECK(again.find("laptop")->address == "laptop");  // The address is the name.
}

TEST_CASE("The list has the sequence of the names") {
    const Computers saved;
    CHECK(saved.names("") == Names{"build server", "laptop", "Office PC", "\xC3\x89tag\xC3\xA8re"});
    CHECK(saved.list.groups() == Names{"Home", "work"});
}

TEST_CASE("A search finds each word in the name, the address and the group") {
    const Computers saved;
    CHECK(saved.names("OFFICE") == Names{"Office PC"});
    CHECK(saved.names("192.168") == Names{"build server"});
    CHECK(saved.names("  work   pc ") == Names{"Office PC"});
    CHECK(saved.names("\xC3\xA9TAG") == Names{"\xC3\x89tag\xC3\xA8re"});
    CHECK(saved.names("work home").empty());
    CHECK(saved.names("PC office-pc:1 Wo") == Names{"Office PC"});

    const std::string work = "WORK";
    const std::string none;
    CHECK(saved.names("", &work) == Names{"build server", "Office PC"});
    CHECK(saved.names("build", &work) == Names{"build server"});
    CHECK(saved.names("", &none) == Names{"laptop"});
}

TEST_CASE("The search box accepts a name, an address or a part of a name") {
    Computers saved;
    CHECK(saved.list.guess(" office pc ")->name == "Office PC");
    CHECK(saved.list.guess("OFFICE-PC:1")->name == "Office PC");
    CHECK(saved.list.guess("serv")->name == "build server");
    CHECK(saved.list.guess("192.168.1.2") == nullptr);  // The list has 192.168.1.20.
    CHECK(saved.list.guess("new-pc") == nullptr);
}

TEST_CASE("A computer can change its name and its group") {
    Computers saved;
    saved.list.put({"office-pc:2", {}, "OFFICE pc", "Home"}, "Office PC");
    CHECK(saved.list.size() == 4);
    CHECK(saved.list.find("office pc")->address == "office-pc:2");
    saved.list.put({"office-pc:2", {}, "Desk", ""}, "OFFICE pc");
    CHECK(saved.list.size() == 4);
    CHECK(saved.list.find("office pc") == nullptr);
    CHECK(saved.list.groups() == Names{"Home", "work"});
    saved.list.remove("DESK");
    saved.list.remove("no such computer");
    CHECK(saved.list.size() == 3);
}

TEST_CASE("The list refuses a wrong computer") {
    Computers saved;
    const std::string before = *readFile(saved.file.path);
    for (const SavedConnection& wrong : std::vector<SavedConnection>{
             {"", {}, "Empty"},
             {"pc:x", {}, "Bad port"},
             {"pc", {}, "--view-only"},
             {"pc", {}, "two\nlines"},
             {"pc", {}, "Name", "two\nlines"},
             {"pc", {}, " office pc "}}) {
        CAPTURE(wrong.name);
        CHECK_THROWS_AS(saved.list.put(wrong), std::invalid_argument);
    }
    CHECK_THROWS_AS(saved.list.put({"pc", {}, "laptop"}, "Office PC"), std::invalid_argument);
    CHECK(*readFile(saved.file.path) == before);
    CHECK(saved.list.size() == 4);
}

TEST_CASE("Two programs can change the list") {
    Computers first;
    ComputerList second(first.file.path);
    second.put({"attic", {}, "Attic"});
    first.list.remove("laptop");
    CHECK(first.list.find("attic"));
    CHECK(second.reload());
    CHECK(second.size() == 4);
    CHECK(second.find("laptop") == nullptr);
}

TEST_CASE("The program does not replace a damaged list") {
    const TemporaryFile file("test-damaged.txt");
    for (const char* text : {"address = pc", "[pc]\nshared = maybe", "[pc]\n[PC]", "[ ]", "[pc]\nnothing"}) {
        CAPTURE(text);
        writeFile(file.path, text);
        ComputerList list(file.path);
        CHECK_THROWS_WITH_AS(list.reload(), doctest::Contains("test-damaged.txt is damaged. Line"), std::runtime_error);
        CHECK_FALSE(list.reload());  // The user gets only one message.
        CHECK_THROWS_AS(list.put({"new", {}}), std::runtime_error);
        CHECK(*readFile(file.path) == text);
    }
}

TEST_CASE("A person can write the list") {
    const TemporaryFile file("test-list.txt");
    writeFile(file.path, "\xEF\xBB\xBF# My computers\r\n[ Office ]\r\naddress = pc\r\nnew-option = 5\r\n");
    ComputerList list(file.path);
    list.reload();
    REQUIRE(list.find("office"));
    CHECK(*list.find("office") == SavedConnection{"pc", {}, "Office"});
}

TEST_CASE("The command line knows the names of the saved computers") {
    Computers saved;
    SavedConnection computer{"attic", {}, "Attic room"};
    computer.options.viewOnly = true;
    saved.list.put(computer);
    CommandLine line({}, &saved.list);
    line.parse({"attic ROOM", "--scaling=actual"});
    CHECK(line.connection().address == "attic");
    CHECK(line.connection().label() == "Attic room");
    CHECK(line.connection().options.viewOnly);
    CHECK(line.connection().options.scaling == ScaleMode::Actual);
}

TEST_CASE("An argument has quotation marks") {
    CHECK(quoteArgument("Office PC") == R"("Office PC")");
    CHECK(quoteArgument(R"(19" screen)") == R"("19\" screen")");
    CHECK(quoteArgument(R"(C:\)") == R"("C:\\")");
    CHECK(quoteArgument(R"(a\"b\c)") == R"("a\\\"b\c")");
}
