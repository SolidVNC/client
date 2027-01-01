// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/server_address.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>

#include "solidvnc/ica/framing.h"
#include "viewer/text_lines.h"
#include "viewer/unicode.h"

namespace solidvnc::viewer {
namespace {

/** The text before an address that selects a protocol, and the usual port of the protocol. */
struct ProtocolInfo {
    Protocol protocol;
    std::string_view prefix;
    std::uint16_t port;
};

/** The first one is the protocol of an address without a prefix. */
constexpr std::array<ProtocolInfo, 3> kProtocols{{{Protocol::Vnc, "vnc://", 5900},
                                                  {Protocol::Rdp, "rdp://", 3389},
                                                  {Protocol::Ica, "ica://", ica::kPort}}};

}  // namespace

ServerAddress parseServerAddress(std::string_view text) {
    text = trim(text);
    const std::size_t end = text.find("://");
    if (end == std::string_view::npos) {
        return {kProtocols[0].protocol, parseEndpoint(text, kProtocols[0].port)};
    }
    const std::string prefix = foldCase(text.substr(0, end + 3));
    for (const ProtocolInfo& info : kProtocols) {
        if (prefix == info.prefix) return {info.protocol, parseEndpoint(text.substr(end + 3), info.port)};
    }
    throw std::invalid_argument("An address can start only with vnc://, rdp:// or ica://.");
}

std::string formatServerAddress(const ServerAddress& address) {
    const auto& info = *std::find_if(kProtocols.begin(), kProtocols.end(),
                                     [&](const ProtocolInfo& item) { return item.protocol == address.protocol; });
    std::string text;
    if (info.protocol != kProtocols[0].protocol) text = info.prefix;
    const std::string& host = address.endpoint.host;
    text += host.find(':') == std::string::npos ? host : "[" + host + "]";
    if (address.endpoint.port != info.port) text += "::" + std::to_string(address.endpoint.port);
    return text;
}

bool hasRdp() noexcept {
#ifdef SOLIDVNC_RDP
    return true;
#else
    return false;
#endif
}

std::string addressExamples() {
    return hasRdp() ? "Examples: office-pc:1, rdp://office-pc for Windows, or ica://office-pc for Citrix"
                    : "Examples: office-pc, office-pc:1, or ica://office-pc for Citrix";
}

}  // namespace solidvnc::viewer
