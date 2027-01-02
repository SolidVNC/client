// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <doctest/doctest.h>

#include <string>

#include "solidvnc/base/files.h"
#include "temporary_directory.h"
#include "viewer/connection_file.h"
#include "viewer/locked_settings.h"

using namespace solidvnc;
using namespace solidvnc::viewer;
using policy::Policy;
using policy::PolicyError;
using solidvnc::test::TemporaryDirectory;

TEST_CASE("Locked settings win over other settings") {
    const LockedSettings locked(Policy::parse("clipboard = off\nrequire-256-bit = yes\nencoding = zrle\nscaling = actual"));
    ViewerOptions options;
    options.encoding = "raw";
    options.sound = false;
    locked.apply(options);
    CHECK_FALSE(options.clipboard);
    CHECK(options.require256Bit);
    CHECK(options.encoding == "zrle");
    CHECK(options.scaling == ScaleMode::Actual);
    CHECK_FALSE(options.sound);  // The policy does not have it.

    for (const char* name : {"clipboard", "require-256-bit", "encoding", "scaling"}) CHECK(locked.has(name));
    for (const char* name : {"sound", "gateway", "no-such-name"}) CHECK_FALSE(locked.has(name));
}

TEST_CASE("Without a policy, nothing is locked") {
    const LockedSettings locked;
    ViewerOptions options;
    locked.apply(options);
    CHECK(options == ViewerOptions{});
    CHECK_FALSE(locked.has("gateway"));
    CHECK_FALSE(locked.has("no-such-name"));
}

TEST_CASE("A policy with an error stops the program") {
    for (const char* text : {"clip-board = off", "clipboard = maybe", "encoding = jpeg", "gateway = ", "access-key = x"}) {
        CAPTURE(text);
        CHECK_THROWS_AS(LockedSettings(Policy::parse(text)), PolicyError);
    }
}

TEST_CASE("The access key goes only to its own gateway") {
    const LockedSettings locked(Policy::parse("gateway = gateway.example.com"));
    CHECK(locked.has("gateway"));
    GatewaySettings other{"other.example.com", "key"};
    locked.apply(other);
    CHECK(other == GatewaySettings{"gateway.example.com", ""});
    GatewaySettings same{"gateway.example.com", "key"};
    locked.apply(same);
    CHECK(same == GatewaySettings{"gateway.example.com", "key"});
}

TEST_CASE("The saved settings cannot change a locked setting") {
    const TemporaryDirectory directory{"locked"};
    {
        SettingsStore store(directory.path);
        store.setDefaults({.viewOnly = true});
        store.setGateway({"other.example.com", "key"});
    }
    SettingsStore store(directory.path, LockedSettings(Policy::parse("files = off\ngateway = gateway.example.com")));
    CHECK(store.defaults().viewOnly);
    CHECK_FALSE(store.defaults().files);
    CHECK(store.gateway() == GatewaySettings{"gateway.example.com", ""});

    store.setDefaults({});
    CHECK_FALSE(store.defaults().files);
    store.setGateway({"gateway.example.com", "new key"});
    CHECK(store.gateway().accessKey == "new key");
    store.setGateway({"other.example.com", "key"});
    CHECK(store.gateway() == GatewaySettings{"gateway.example.com", ""});
}

TEST_CASE("The files for the Group Policy editor have all settings") {
    const policy::Template files = makePolicyTemplate();
    for (const OptionInfo& info : optionTable()) {
        CAPTURE(info.name);
        CHECK(files.admx.find("valueName=\"" + std::string(info.name) + "\"") != std::string::npos);
        CHECK(files.adml.find(">" + std::string(info.name) + "</string>") != std::string::npos);
    }
    CHECK(files.admx.find("valueName=\"gateway\"") != std::string::npos);
}
