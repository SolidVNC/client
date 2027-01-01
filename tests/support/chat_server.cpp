// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// A SolidVNC server for tests/gui/run.sh. It sends a chat message first,
// answers each message, and stops when the client disconnects.
#include <chrono>
#include <cstdio>
#include <thread>

#include "solidvnc_server.h"

using namespace solidvnc;

/** Start the server, and write its address to the standard output. */
int main() {
    test::SolidVncServer server({640, 400}, Feature::Chat);
    std::puts(server.address().c_str());
    std::fflush(stdout);
    // The viewer gets the message after the sign-in. Then the window is ready.
    for (int i = 0; i < 300 && !server.sendChat("Welcome"); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    server.wait();
    return 0;
}
