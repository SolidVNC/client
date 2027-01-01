// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <atomic>
#include <memory>

#include "solidvnc/base/session.h"
#include "viewer/options.h"
#include "viewer/server_address.h"

namespace solidvnc::viewer {

/**
 * Make the session for the protocol of a server.
 *
 * The function can connect to the network and wait for the server. A session
 * that this function did not connect does it in Session::run().
 *
 * @param server    The server.
 * @param options   The settings of the connection.
 * @param screen    The size to ask for, if the server makes a new screen for
 *     each user. RDP and Citrix servers do this, and VNC servers do not.
 * @param listener  Receives the events. It must exist longer than the session.
 * @param stop      Set it to true to stop the connection attempt.
 * @throws Error  The program cannot connect, or it does not have the protocol.
 */
std::unique_ptr<Session> makeSession(const ServerAddress& server, const ViewerOptions& options, Size screen,
                                     SessionListener& listener, const std::atomic<bool>& stop);

}  // namespace solidvnc::viewer
