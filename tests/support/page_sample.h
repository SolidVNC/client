// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "solidvnc/base/disk_stream.h"
#include "solidvnc/print/page_images.h"

namespace solidvnc::test {

/**
 * Make a file with page images. Each page is white, and has a blue area in the
 * middle. For a gray page, this area is dark.
 * @param path    The path of the new file.
 * @param pages   The number of pages.
 * @param format  The format of the pages. The default is A4 with 100 dots in 25.4 mm.
 */
inline void writePageImages(const std::string& path, int pages, const print::PageFormat& format = {827, 1169, 100}) {
    const auto out = createDiskStream(path);
    print::PageImageWriter writer(*out);
    const std::size_t depth = format.color ? 3 : 1;
    const std::vector<std::uint8_t> white(format.rowBytes(), 0xFF);
    std::vector<std::uint8_t> middle = white;
    for (std::size_t i = middle.size() / depth / 4 * depth; i < middle.size() / depth * 3 / 4 * depth; ++i) {
        middle[i] = depth == 3 && i % 3 == 2 ? 0xC0 : 0x20;
    }
    for (int page = 0; page < pages; ++page) {
        writer.beginPage(format);
        for (int y = 0; y < format.height; ++y) {
            writer.writeRows(y >= format.height / 4 && y < format.height * 3 / 4 ? middle : white);
        }
    }
    writer.finish();
}

}  // namespace solidvnc::test
