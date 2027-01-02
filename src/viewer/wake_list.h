// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "solidvnc/base/endpoint.h"
#include "solidvnc/base/wake.h"

namespace solidvnc::viewer {

/**
 * Keeps the network cards of the computers in a file, to start the computers later.
 *
 * Only a computer that the user connected to can add its cards. They are not
 * in connection files, thus a file from a stranger cannot send packets.
 */
class WakeList {
public:
    /**
     * Select the file. docs/files.md gives the format.
     * @param path  The UTF-8 path. If it is empty, the list is always empty.
     */
    explicit WakeList(std::string path) : path_(std::move(path)) {}

    /**
     * Get the network cards of a computer.
     * @param server  The address.
     * @return The cards. It is empty if the computer is not in the list.
     */
    std::vector<NetworkCard> cards(const Endpoint& server) const;

    /**
     * Replace the network cards of a computer, and save the file if they changed.
     * @param server  The address.
     * @param cards   The cards. An empty list removes the computer.
     * @throws std::runtime_error  The program cannot write the file.
     */
    void remember(const Endpoint& server, const std::vector<NetworkCard>& cards) const;

private:
    std::string path_;
};

/** Get the path of the list for the user of this computer. */
std::string wakeListPath();

}  // namespace solidvnc::viewer
