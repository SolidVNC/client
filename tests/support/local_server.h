// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "solidvnc/base/byte_writer.h"

namespace solidvnc::test {

/** A server on this computer for one connection. The test operates it step by step. */
class LocalServer {
public:
    /** Start to listen on a free port. */
    LocalServer();
    ~LocalServer();
    LocalServer(const LocalServer&) = delete;
    LocalServer& operator=(const LocalServer&) = delete;

    /** Get the address for a viewer. */
    std::string address() const { return "127.0.0.1::" + std::to_string(port_); }

    /** Wait for the connection. */
    void accept();

    /**
     * Send data to the viewer.
     * @param data  The data.
     */
    void send(const ByteWriter& data);

    /**
     * Receive data from the viewer.
     * @param length  The number of bytes. The result has fewer bytes if the connection ends.
     */
    std::vector<std::uint8_t> receive(std::size_t length);

    /** End the connection. */
    void close();

private:
    std::intptr_t listener_;
    std::intptr_t peer_;
    std::uint16_t port_ = 0;
};

}  // namespace solidvnc::test
