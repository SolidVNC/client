// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/server_address.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <utility>

#include "solidvnc/ica/framing.h"
#include "solidvnc/p2p/gateway.h"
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

/**
 * Read a code for the gateway.
 *
 * A computer can have a name with the letters of a permanent code. Thus this
 * code must have its hyphens or spaces.
 *
 * @param text  The text.
 * @return The code without hyphens, or nothing if the text is not a code.
 */
std::optional<std::string> readCode(std::string_view text) {
    try {
        const std::string code = p2p::parseGatewayCode(text);
        std::string groups = foldCase(text);
        std::replace(groups.begin(), groups.end(), ' ', '-');
        const bool digits = code.find_first_not_of("0123456789") == std::string::npos;
        if (digits || groups == p2p::formatGatewayCode(code)) return code;
    } catch (const std::invalid_argument&) {
        // The text is a usual address.
    }
    return std::nullopt;
}

}  // namespace

ServerAddress parseServerAddress(std::string_view text) {
    text = trim(text);
    const std::size_t end = text.find("://");
    if (end == std::string_view::npos) {
        if (auto code = readCode(text)) return {Protocol::Code, {std::move(*code), 0}};
        return {kProtocols[0].protocol, parseEndpoint(text, kProtocols[0].port)};
    }
    const std::string prefix = foldCase(text.substr(0, end + 3));
    for (const ProtocolInfo& info : kProtocols) {
        if (prefix == info.prefix) return {info.protocol, parseEndpoint(text.substr(end + 3), info.port)};
    }
    throw std::invalid_argument("An address can start only with vnc://, rdp:// or ica://.");
}

std::string formatServerAddress(const ServerAddress& address) {
    if (address.protocol == Protocol::Code) return p2p::formatGatewayCode(address.endpoint.host);
    const auto& info = *std::find_if(kProtocols.begin(), kProtocols.end(),
                                     [&](const ProtocolInfo& item) { return item.protocol == address.protocol; });
    std::string text;
    const std::string& host = address.endpoint.host;
    // Without the prefix, a computer with such a name becomes a code.
    if (info.protocol != kProtocols[0].protocol || readCode(host)) text = info.prefix;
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
    return hasRdp() ? "Examples: office-pc:1, rdp://windows-pc, ica://citrix-pc, or the code 123-456-789"
                    : "Examples: office-pc, office-pc:1, ica://citrix-pc, or the code 123-456-789";
}

}  // namespace solidvnc::viewer
