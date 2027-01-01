// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <optional>
#include <string>

#include "solidvnc/base/endpoint.h"
#include "solidvnc/base/identity.h"

namespace solidvnc::viewer {

/**
 * Get the name of a server for a list. All of the notations for one
 * address, for example "PC:1" and "pc::5901", have the same name.
 * @param server  The address.
 */
std::string serverName(const Endpoint& server);

/** Why the user must decide if a server is the correct one. */
enum class TrustQuestion {
    New,      ///< The user did not connect to this server before.
    Changed,  ///< The certificate is not the same as before.
    Missing,  ///< The server had a certificate before, but shows none now.
};

/**
 * Get the sentences that explain a question to the user.
 * @param question  The question.
 * @param gateway   True if the question is about the gateway, and not about a computer.
 */
std::string trustText(TrustQuestion question, bool gateway = false);

/** Keeps the certificates that the user accepted in a file. */
class ServerTrust {
public:
    /**
     * Read the file. A file that is not there is an empty list.
     * @param path  The UTF-8 path of the file.
     * @throws std::runtime_error  The file is damaged.
     */
    explicit ServerTrust(std::string path);

    /**
     * Find if the user must decide about a server.
     * @param server    The address.
     * @param identity  The identity, or null if the server shows none.
     * @return The question, or nothing if the server is the same as before.
     */
    std::optional<TrustQuestion> examine(const Endpoint& server, const ServerIdentity* identity) const;

    /**
     * Add a server that the user accepted, and save the file.
     * @param server    The address.
     * @param identity  The identity.
     */
    void accept(const Endpoint& server, const ServerIdentity& identity);

private:
    /** Read the file, if there is one. */
    void load();

    std::string path_;
    KnownServers servers_;
};

/** Get the path of the file for the user of this computer. */
std::string knownServersPath();

}  // namespace solidvnc::viewer
