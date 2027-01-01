// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "viewer/server_link.h"

using namespace solidvnc;
using namespace solidvnc::viewer;

TEST_CASE("A link has a computer and a port") {
    const std::vector<std::pair<std::string, ServerAddress>> links = {
        {"vnc://office-pc", {Protocol::Vnc, {"office-pc", 5900}}},
        {"VNC://office-pc/", {Protocol::Vnc, {"office-pc", 5900}}},
        {"vnc://office-pc:5901", {Protocol::Vnc, {"office-pc", 5901}}},
        {"vnc://office-pc:1", {Protocol::Vnc, {"office-pc", 1}}},
        {"vnc://office-pc:", {Protocol::Vnc, {"office-pc", 5900}}},
        {"vnc://[2001:db8::1]:5902/", {Protocol::Vnc, {"2001:db8::1", 5902}}},
        {"vnc://sam:secret@office-pc:5901?VncPassword=x", {Protocol::Vnc, {"office-pc", 5901}}},
        {"vnc://good.example@bad.example", {Protocol::Vnc, {"bad.example", 5900}}},
        {"ica://office-pc:1495", {Protocol::Ica, {"office-pc", 1495}}},
        {"rdp://192.0.2.7", {Protocol::Rdp, {"192.0.2.7", 3389}}},
        {"rdp://full%20address=s:office-pc:3390&audiomode=i:2", {Protocol::Rdp, {"office-pc", 3390}}},
        {"rdp://audiomode=i:2&Full%20Address=s:office-pc", {Protocol::Rdp, {"office-pc", 3389}}},
    };
    for (const auto& [link, address] : links) {
        CAPTURE(link);
        CHECK(parseLink(link) == address);
        CHECK(parseServerAddress(formatServerAddress(address)) == address);
    }
}

TEST_CASE("An incorrect link stops the program") {
    for (const std::string link :
         {"", "office-pc", "http://office-pc", "file:///secret.solidvnc", "vnc://", "vnc:///", "vnc://:5900",
          "vnc://--view-only", "vnc://pc:0", "vnc://pc:65536", "vnc://pc:59x", "vnc://pc::5900", "vnc://pc name",
          "vnc://pc%20name", "vnc://pc\n", "vnc://pc\"", "vnc://[::1", "vnc://[]", "vnc://[::1]5", "vnc://[pc]",
          "rdp://full%20address=s:", "rdp://full%20address=i:pc"}) {
        CAPTURE(link);
        CHECK_THROWS_AS(parseLink(link), std::invalid_argument);
    }
    CHECK_THROWS_AS(parseLink("vnc://" + std::string(254, 'a')), std::invalid_argument);
}

TEST_CASE("A link permits no other arguments") {
    CHECK_FALSE(linkFromArguments({}));
    CHECK_FALSE(linkFromArguments({"office-pc"}));
    CHECK(linkFromArguments({"--link", "vnc://pc"}) == "vnc://pc");
    CHECK_THROWS_AS(linkFromArguments({"--link"}), std::invalid_argument);
    CHECK_THROWS_AS(linkFromArguments({"--link", "vnc://pc", "--require-256-bit=no"}), std::invalid_argument);
}
