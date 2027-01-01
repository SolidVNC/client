// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// A SolidVNC server for tests/gui/run.sh. It answers each chat message,
// accepts each file, and stops when the client disconnects.
//
// Parameters:
//   chat             Send a chat message first.
//   files DIR PATH   Save the files in DIR, and send the file or folder PATH first.
//   sound            Play a tone of 1000 Hz for one second.
//   print            Make a document with one page, and print it with the title "Test page".
//   sign-in [ISSUER]  Accept the password "secret" or any token of an account
//                    service, and then ask for the code 123456.
//   gateway          Wait for a client at a gateway with the access key "key". The
//                    output also has the one-time code.
//   recording        Change the color of the screen each 0.1 seconds.
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "gateway_computer.h"
#include "page_sample.h"
#include "solidvnc/base/files.h"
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

/**
 * Print one page at the client.
 * @param server  The server.
 */
void printPage(test::SolidVncServer& server) {
    const std::string path = "document-of-the-server";
    removeFile(path);
    test::writePageImages(path, 1);
    const Printer printer = server.waitForPrinter();
    std::printf("Printer: %s, %d x %d\n", printer.name.c_str(), printer.paperWidth, printer.paperHeight);
    std::fflush(stdout);
    server.print(path, {.title = "Test page"});
}

/**
 * Examine a client, and ask it for a code.
 * @param attempt  The data of the client.
 */
rfb::Decision askForCode(const rfb::SignInAttempt& attempt) {
    if (attempt.token().empty() && !attempt.matches("secret")) return rfb::Decision::refuse("The password is not correct.");
    const auto answers = attempt.ask({"We sent a message to your telephone.\nIt has a code with six digits.",
                                      {{"Code from your telephone", true}}});
    const bool good = answers && answers->front() == "123456";
    return good ? rfb::Decision::accept() : rfb::Decision::refuse("The code is not correct.");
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
    const bool signIn = part == "sign-in";
    const bool gateway = part == "gateway";
    if (!files && !recording && !signIn && !gateway && part != "chat" && part != "sound" && part != "print") {
        std::fputs("Usage: test_server chat | files DIR PATH | sound | print | recording | gateway | sign-in [ISSUER]\n", stderr);
        return 2;
    }
    const Feature features = Feature::Chat | Feature::FilesToServer | Feature::FilesToClient | Feature::Sound |
                             Feature::Recording | Feature::Printing;
    test::SignInRules rules;
    if (signIn) rules = {.decide = askForCode, .password = true};
    if (signIn && count == 3) rules.tokens = {{TokenType::OpenIdConnect, values[2], "solidvnc", "openid"}};
    std::optional<test::GatewayComputer> computer;
    if (gateway) rules.accept = [&host = computer.emplace("key")] { return host.accept(); };
    test::SolidVncServer server({640, 400}, features, files ? values[2] : ".", rules);
    std::puts(gateway ? computer->gateway().address.c_str() : server.address().c_str());
    if (gateway) std::puts(computer->oneTimeCode().c_str());
    std::fflush(stdout);
    if (files) server.sendFiles(values[3]);
    else if (part == "sound") playSound(server);
    else if (part == "print") printPage(server);
    else if (recording) changeColors(server);
    else if (signIn || gateway) server.wait();
    else eventually([&] { return server.sendChat("Welcome"); });
    server.wait();
    return 0;
}
