// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "local_server.h"

#include <stdexcept>

#ifdef _WIN32
#include <winsock.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace solidvnc::test {
namespace {

#ifdef _WIN32
using Socket = SOCKET;
using Length = int;
/** Close a socket. */
void closeSocket(Socket handle) { closesocket(handle); }
/** Start the sockets of Windows. The system stops them at the end of the program. */
void startSockets() {
    WSADATA data;
    if (WSAStartup(MAKEWORD(1, 1), &data) != 0) throw std::runtime_error("There are no sockets.");
}
#else
using Socket = int;
using Length = socklen_t;
/** Close a socket. */
void closeSocket(Socket handle) { ::close(handle); }
/** Do nothing. Only Windows must start its sockets. */
void startSockets() {}
#endif

constexpr std::intptr_t kNone = -1;

/**
 * Stop the test if a socket function failed.
 * @param good  False after a failure.
 */
void require(bool good) {
    if (!good) throw std::runtime_error("The test server failed.");
}

}  // namespace

LocalServer::LocalServer() : listener_(kNone), peer_(kNone) {
    startSockets();
    listener_ = static_cast<std::intptr_t>(socket(AF_INET, SOCK_STREAM, 0));
    const auto handle = static_cast<Socket>(listener_);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    Length length = sizeof address;
    require(bind(handle, reinterpret_cast<sockaddr*>(&address), length) == 0);
    require(listen(handle, 1) == 0);
    require(getsockname(handle, reinterpret_cast<sockaddr*>(&address), &length) == 0);
    port_ = ntohs(address.sin_port);
}

LocalServer::~LocalServer() {
    close();
    closeSocket(static_cast<Socket>(listener_));
}

void LocalServer::accept() {
    peer_ = static_cast<std::intptr_t>(::accept(static_cast<Socket>(listener_), nullptr, nullptr));
    require(peer_ != kNone);
}

void LocalServer::send(const ByteWriter& data) {
    const auto bytes = data.data();
    std::size_t done = 0;
    while (done < bytes.size()) {
        const auto count = ::send(static_cast<Socket>(peer_), reinterpret_cast<const char*>(bytes.data() + done),
                                  static_cast<int>(bytes.size() - done), 0);
        require(count > 0);
        done += static_cast<std::size_t>(count);
    }
}

std::vector<std::uint8_t> LocalServer::receive(std::size_t length) {
    std::vector<std::uint8_t> data(length);
    std::size_t done = 0;
    while (done < length) {
        const auto count = recv(static_cast<Socket>(peer_), reinterpret_cast<char*>(data.data() + done),
                                static_cast<int>(length - done), 0);
        if (count <= 0) break;
        done += static_cast<std::size_t>(count);
    }
    data.resize(done);
    return data;
}

void LocalServer::close() {
    if (peer_ != kNone) closeSocket(static_cast<Socket>(peer_));
    peer_ = kNone;
}

}  // namespace solidvnc::test
