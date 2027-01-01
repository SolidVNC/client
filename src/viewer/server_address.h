// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <string>
#include <string_view>

#include "solidvnc/base/endpoint.h"

namespace solidvnc::viewer {

/** How the program speaks to the remote computer. */
enum class Protocol {
    Vnc,
    Rdp,  ///< Windows Remote Desktop. Refer to hasRdp().
    Ica,  ///< Citrix servers.
    Code,  ///< A SolidVNC server that the gateway finds.
};

/** The address of a remote computer and its protocol. */
struct ServerAddress {
    Protocol protocol = Protocol::Vnc;
    Endpoint endpoint;  ///< For Protocol::Code, the host is the code without hyphens, and the port is 0.

    bool operator==(const ServerAddress&) const = default;
};

/**
 * Read the address that a person gives. docs/files.md gives the forms.
 * @param text  The address, for example "office-pc:1" or "rdp://office-pc".
 * @throws std::invalid_argument  The text is not a correct address. The
 *     message is for a person.
 */
ServerAddress parseServerAddress(std::string_view text);

/**
 * Write an address in a form that parseServerAddress() reads.
 * @param address  The address.
 */
std::string formatServerAddress(const ServerAddress& address);

/** Tell if this program can connect to RDP servers. It is an option of the build. */
bool hasRdp() noexcept;

/** Get examples of addresses for a person. They are only for the protocols of this program. */
std::string addressExamples();

}  // namespace solidvnc::viewer
