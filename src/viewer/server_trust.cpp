// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/server_trust.h"

#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "viewer/files.h"

namespace solidvnc::viewer {
namespace {

/**
 * Get the name of a server in the list. All of the notations for one
 * address, for example "PC:1" and "pc::5901", have the same name.
 * @param server  The address.
 */
std::string listName(const Endpoint& server) {
    std::string name = server.host + "::" + std::to_string(server.port);
    std::transform(name.begin(), name.end(), name.begin(),
                   [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; });
    return name;
}

}  // namespace

const char* trustText(TrustQuestion question) {
    switch (question) {
        case TrustQuestion::New:
            return "This is the first connection to this computer. If you can, compare the catchphrase "
                   "with the person at the other computer.";
        case TrustQuestion::Changed:
            return "WARNING: This computer does not have the same identity as before. A different "
                   "computer can be between you and it. Continue only if you know the reason.";
        case TrustQuestion::Missing:
            return "WARNING: This computer had a certificate before, but it shows none now. A different "
                   "computer can be between you and it. Continue only if you know the reason.";
    }
    return "";
}

ServerTrust::ServerTrust(std::string path) : path_(std::move(path)) {
    const auto text = readFile(path_);
    if (!text) return;
    try {
        std::istringstream file(*text);
        servers_.load(file);
    } catch (const std::runtime_error& error) {
        throw std::runtime_error("The file " + path_ + " is damaged. " + error.what());
    }
}

std::optional<TrustQuestion> ServerTrust::examine(const Endpoint& server,
                                                  const ServerIdentity* identity) const {
    const std::string name = listName(server);
    if (identity == nullptr) {
        return servers_.knows(name) ? std::optional(TrustQuestion::Missing) : std::nullopt;
    }
    switch (servers_.check(name, *identity)) {
        case KnownServers::Match::Same: return std::nullopt;
        case KnownServers::Match::Changed: return TrustQuestion::Changed;
        case KnownServers::Match::New: break;
    }
    return TrustQuestion::New;
}

void ServerTrust::accept(const Endpoint& server, const ServerIdentity& identity) {
    servers_.remember(listName(server), identity);
    std::ostringstream file;
    servers_.save(file);
    writeFile(path_, file.str());
}

std::string knownServersPath() { return joinPath(settingsDirectory(), "known-servers.txt"); }

}  // namespace solidvnc::viewer
