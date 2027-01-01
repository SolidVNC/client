// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// A SolidVNC server for tests/gui/run.sh. It answers each chat message,
// accepts each file, and stops when the client disconnects.
//
// Parameters:
//   chat             Send a chat message first.
//   files DIR PATH   Save the files in DIR, and send the file or folder PATH first.
//   sound            Play a tone of 1000 Hz for one second.
//   recording        Change the color of the screen each 0.1 seconds.
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

#include "solidvnc_server.h"

using namespace solidvnc;
using std::chrono::milliseconds;

namespace {

/**
 * Do a function until it is successful, or for 30 seconds. The client
 * can get data only after its sign-in.
 * @param action  The function. It gives true after a success.
 */
template <class Action>
void eventually(Action action) {
    for (int i = 0; i < 300 && !action(); ++i) std::this_thread::sleep_for(milliseconds(100));
}

/**
 * Send a tone of 1000 Hz for one second, in blocks of 10 ms.
 * @param server  The server.
 */
void playSound(test::SolidVncServer& server) {
    constexpr SoundFormat kFormat{48000, 2};
    // A block has ten full waves, thus the same block is correct each time.
    std::vector<std::int16_t> block(960);
    for (std::size_t i = 0; i < block.size(); ++i) {
        const double time = static_cast<double>(i / 2) / kFormat.rate;
        block[i] = static_cast<std::int16_t>(10000 * std::sin(time * 1000 * 2 * 3.14159265));
    }
    eventually([&] { return server.sendSound(kFormat, block); });
    for (int i = 1; i < 100; ++i) {
        std::this_thread::sleep_for(milliseconds(10));
        server.sendSound(kFormat, block);
    }
}

/**
 * Change the color of the screen for 60 seconds.
 * @param server  The server.
 */
void changeColors(test::SolidVncServer& server) {
    for (std::uint32_t step = 0; step < 600; ++step) {
        server.fill(0x204080 + step % 16 * 0x080400);
        std::this_thread::sleep_for(milliseconds(100));
    }
}

}  // namespace

/**
 * Start the server, and write its address to the standard output.
 * @param count   The number of arguments.
 * @param values  The arguments.
 * @return 0, or 2 after wrong arguments.
 */
int main(int count, char** values) {
    const std::string part = count > 1 ? values[1] : "";
    const bool files = part == "files" && count == 4;
    const bool recording = part == "recording";
    if (!files && !recording && part != "chat" && part != "sound") {
        std::fputs("Usage: test_server chat | files DIR PATH | sound | recording\n", stderr);
        return 2;
    }
    const Feature features = Feature::Chat | Feature::FilesToServer | Feature::FilesToClient | Feature::Sound |
                             Feature::Recording;
    test::SolidVncServer server({640, 400}, features, files ? values[2] : ".");
    std::puts(server.address().c_str());
    std::fflush(stdout);
    if (files) server.sendFiles(values[3]);
    else if (part == "sound") playSound(server);
    else if (recording) changeColors(server);
    else eventually([&] { return server.sendChat("Welcome"); });
    server.wait();
    return 0;
}
