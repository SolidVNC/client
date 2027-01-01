// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/gateway.h"

#include <stdexcept>

#include "solidvnc/base/files.h"
#include "solidvnc/p2p/gateway.h"
#include "viewer/text_lines.h"

namespace solidvnc::viewer {
namespace {

constexpr std::string_view kAddress = "address";
constexpr std::string_view kAccessKey = "access-key";

}  // namespace

Endpoint parseGatewayAddress(const std::string& address) {
    if (trim(address).empty()) {
        throw std::invalid_argument("A code needs a gateway. Type the address of the gateway in the options.");
    }
    return parseEndpoint(trim(address), p2p::kGatewayPort);
}

GatewaySettings loadGateway(const std::string& path) {
    GatewaySettings result;
    const auto text = readFile(path);
    if (!text) return result;
    try {
        forEachLine(*text, [&](std::string_view line) {
            if (line.front() == '#') return;
            const auto [name, value] = splitSetting(line);
            if (name == kAddress) result.address = value;
            if (name == kAccessKey) result.accessKey = value;
        });
    } catch (const std::invalid_argument&) {
        return {};
    }
    return result;
}

void saveGateway(const std::string& path, const GatewaySettings& settings) {
    std::string text;
    text.append(kAddress).append(" = ").append(settings.address).append("\n");
    text.append(kAccessKey).append(" = ").append(settings.accessKey).append("\n");
    writeFile(path, text, FileAccess::Owner);
}

bool hasOneTimeCode(const ServerAddress& server) {
    // A permanent code has more characters, and can also have only digits.
    return server.protocol == Protocol::Code && server.endpoint.host.size() == 9;
}

const char* pathText(p2p::DirectPath path) {
    switch (path) {
        case p2p::DirectPath::Local: return "in your network";
        case p2p::DirectPath::Public: return "direct, through the routers";
        case p2p::DirectPath::Relayed: break;
    }
    return "through a relay server";
}

}  // namespace solidvnc::viewer
