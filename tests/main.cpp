// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include <chrono>
#include <cstdio>
#include <iostream>
#include <thread>
#ifdef __MSDOS__
#include <unistd.h>
#endif

int main(int argc, char** argv) {
    std::cout << std::unitbuf;
#ifdef __MSDOS__
    std::thread([] {
        for (int i = 0; i < 100; ++i) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            std::cout << "alive " << i << '\n';
        }
        _exit(3);
    }).detach();
#endif
    doctest::Context context(argc, argv);
    context.setOption("duration", true);
    context.setOption("success", true);
    return context.run();
}
