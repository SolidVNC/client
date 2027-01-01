// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The gateway of the user. It finds a computer that is behind a router.
#pragma once

#include <string>

#include "solidvnc/base/endpoint.h"
#include "solidvnc/p2p/direct_connection.h"
#include "viewer/server_address.h"

namespace solidvnc::viewer {

/** The gateway that the user selected. */
struct GatewaySettings {
    std::string address{};    ///< Empty if the user selected none.
    std::string accessKey{};  ///< Empty if the gateway needs none.

    bool operator==(const GatewaySettings&) const = default;
};

/**
 * Read the address of a gateway.
 * @param address  The address, for example "gateway.example.com".
 * @throws std::invalid_argument  The address is empty or not correct. The message is for a person.
 */
Endpoint parseGatewayAddress(const std::string& address);

/**
 * Read the file with the gateway.
 * @param path  The UTF-8 path. A file that is not there, or that is damaged, gives no gateway.
 */
GatewaySettings loadGateway(const std::string& path);

/**
 * Write the file with the gateway. Only the user can read it.
 * @param path      The UTF-8 path.
 * @param settings  The gateway.
 * @throws std::runtime_error  The program cannot write the file.
 */
void saveGateway(const std::string& path, const GatewaySettings& settings);

/**
 * Tell if a computer has a one-time code. Such a code is good for one connection.
 * @param server  The address of the computer.
 */
bool hasOneTimeCode(const ServerAddress& server);

/**
 * Get a text for the user about the path of the data.
 * @param path  The path.
 */
const char* pathText(p2p::DirectPath path);

}  // namespace solidvnc::viewer
