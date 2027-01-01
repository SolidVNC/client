// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// Measures how fast page images become a PDF file, with synthetic A4 pages of
// 300 dots in 25.4 mm. Refer to docs/benchmarks.md.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <random>
#include <vector>

#include "solidvnc/base/stream.h"
#include "solidvnc/print/page_images.h"
#include "viewer/page_pdf.h"

using namespace solidvnc;

namespace {

constexpr print::PageFormat kPage{.width = 2480, .height = 3508, .dpi = 300, .color = true};

/** A file in memory. */
class MemoryFile final : public InputStream, public OutputStream {
public:
    std::vector<std::uint8_t> data;
    std::size_t position = 0;

    void write(std::span<const std::uint8_t> bytes) override { data.insert(data.end(), bytes.begin(), bytes.end()); }
    std::size_t readSome(std::span<std::uint8_t> out) override {
        const std::size_t count = std::min(out.size(), data.size() - position);
        std::copy_n(data.begin() + static_cast<std::ptrdiff_t>(position), count, out.begin());
        position += count;
        return count;
    }
};

/**
 * Measure one page, and write a line of the table.
 * @param name   The name of the page.
 * @param pixel  Gives a byte of the page. The parameters are the position in the row and the row.
 */
template <class Pixel>
void run(const char* name, Pixel pixel) {
    MemoryFile page;
    print::PageImageWriter writer(page);
    writer.beginPage(kPage);
    std::vector<std::uint8_t> row(kPage.rowBytes());
    for (int y = 0; y < kPage.height; ++y) {
        for (std::size_t x = 0; x < row.size(); ++x) row[x] = pixel(static_cast<int>(x), y);
        writer.writeRows(row);
    }
    writer.finish();

    double best = 1e9;
    std::size_t size = 0;
    for (int i = 0; i < 5; ++i) {
        MemoryFile pdf;
        page.position = 0;
        const auto start = std::chrono::steady_clock::now();
        viewer::convertToPdf(page, pdf);
        const std::chrono::duration<double, std::milli> time = std::chrono::steady_clock::now() - start;
        best = std::min(best, time.count());
        size = pdf.data.size();
    }
    std::printf("| %s | %zu KB | %zu KB | %.0f ms |\n", name, page.data.size() / 1000, size / 1000, best);
}

}  // namespace

/** Measure all pages. */
int main() {
    std::mt19937 random(1);
    std::puts("| Page | Page images | PDF | Time |");
    std::puts("| --- | --- | --- | --- |");
    run("White", [](int, int) { return std::uint8_t{0xFF}; });
    // Lines of blocks with different widths have the same quantity of ink as text.
    std::vector<std::uint8_t> letters(1 << 16);
    for (auto& letter : letters) letter = random() % 2 == 0 ? 0x00 : 0xFF;
    run("Text", [&](int x, int y) {
        const bool line = y % 60 < 36;
        return line ? letters[static_cast<std::size_t>(y / 60 * 512 + y % 60 / 6 * 97 + x / 15) % letters.size()]
                    : std::uint8_t{0xFF};
    });
    run("A photo with noise", [&](int x, int y) {
        return static_cast<std::uint8_t>((x / 30 + y / 20) % 200 + static_cast<int>(random() % 8));
    });
}
