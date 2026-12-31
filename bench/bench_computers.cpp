// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// Measures the list of saved computers with synthetic lists, and compares
// one file for the list with one file for each computer.
// Refer to docs/benchmarks.md.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <utility>

#include "solidvnc/base/files.h"
#include "viewer/computer_list.h"

using namespace solidvnc;
using namespace solidvnc::viewer;

namespace {

/**
 * Measure a function.
 * @param action  The function.
 * @return The shortest time of some calls, in milliseconds.
 */
template <class Action>
double measure(Action action) {
    double best = 1e9;
    for (int i = 0; i < 7; ++i) {
        const auto start = std::chrono::steady_clock::now();
        action();
        const std::chrono::duration<double, std::milli> time = std::chrono::steady_clock::now() - start;
        best = std::min(best, time.count());
    }
    return best;
}

/**
 * Make a synthetic computer.
 * @param number  A different number for each computer.
 */
SavedConnection makeComputer(int number) {
    const std::string text = std::to_string(number);
    SavedConnection computer{"host-" + text + ".example.net:1", {}, "Computer " + text,
                             "Group " + std::to_string(number % 20)};
    computer.options.viewOnly = number % 3 == 0;
    return computer;
}

/**
 * Measure one size of the list, and write a line of the table.
 * @param count      The number of computers.
 * @param directory  An empty directory for the files.
 */
void run(int count, const std::filesystem::path& directory) {
    const std::string path = (directory / "computers.txt").string();
    const std::filesystem::path many = directory / std::to_string(count);
    std::filesystem::create_directory(many);
    const ViewerOptions usual;
    std::string text;
    for (int i = 0; i < count; ++i) {
        SavedConnection computer = makeComputer(i);
        writeFile((many / (std::to_string(i) + ".solidvnc")).string(), formatConnection(computer, &usual));
        const std::string name = std::exchange(computer.name, "");
        text += "[" + name + "]\n" + formatConnection(computer, &usual);
    }
    writeFile(path, text);

    ComputerList list(path);
    const double load = measure([&] {
        list = ComputerList(path);
        list.reload();
    });
    std::size_t found = 0;
    const double loadMany = measure([&] {
        for (const auto& entry : std::filesystem::directory_iterator(many)) {
            found += parseConnection(*readFile(entry.path().string())).address.size();
        }
    });
    const double unchanged = measure([&] { found += list.reload() ? 1 : 0; });
    const double search = measure([&] { found += list.search("group 7 99").size(); });
    const double save = measure([&] { list.put(makeComputer(0), "Computer 0"); });
    std::printf("| %d | %.2f ms | %.2f ms | %.2f ms | %.2f ms | %.2f ms |\n", count, load, loadMany, unchanged,
                search, save);
    if (found == 0) std::puts("The search found nothing.");
}

}  // namespace

/** Measure all sizes. */
int main() {
    const auto directory = std::filesystem::temp_directory_path() / "solidvnc-bench-computers";
    std::filesystem::remove_all(directory);
    std::filesystem::create_directory(directory);
    std::puts("| Computers | Read one file | Read many files | Examine for a change | Search | Save |");
    std::puts("| --- | --- | --- | --- | --- | --- |");
    for (const int count : {10, 100, 1000, 10000}) run(count, directory);
    std::filesystem::remove_all(directory);
}
