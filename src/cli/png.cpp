// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "cli/png.h"

#include <zlib.h>

#include <new>
#include <string_view>

namespace solidvnc::viewer {
namespace {

/**
 * Add a 32-bit number, with the high byte first.
 * @param out    The text to add to.
 * @param value  The number.
 */
void append32(std::string& out, std::uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<char>(value >> shift));
}

/**
 * Add one block of a PNG file.
 * @param out   The file.
 * @param type  The four letters of the block type.
 * @param data  The contents.
 */
void appendChunk(std::string& out, std::string_view type, std::string_view data) {
    append32(out, static_cast<std::uint32_t>(data.size()));
    const std::size_t start = out.size();
    out.append(type).append(data);
    const auto* bytes = reinterpret_cast<const Bytef*>(out.data() + start);
    append32(out, static_cast<std::uint32_t>(crc32(0, bytes, static_cast<uInt>(out.size() - start))));
}

}  // namespace

std::string encodePng(const Framebuffer& picture) {
    const Size size = picture.size();
    // Each row starts with its filter number. Filter 0 keeps the pixels.
    std::string raw;
    raw.reserve(static_cast<std::size_t>(size.height) * (static_cast<std::size_t>(size.width) * 3 + 1));
    for (int y = 0; y < size.height; ++y) {
        raw.push_back('\0');
        const Pixel* row = picture.row(y);
        for (int x = 0; x < size.width; ++x) {
            raw.push_back(static_cast<char>(row[x] >> 16));
            raw.push_back(static_cast<char>(row[x] >> 8));
            raw.push_back(static_cast<char>(row[x]));
        }
    }
    uLongf length = compressBound(static_cast<uLong>(raw.size()));
    std::string data(length, '\0');
    if (compress(reinterpret_cast<Bytef*>(data.data()), &length,
                 reinterpret_cast<const Bytef*>(raw.data()), static_cast<uLong>(raw.size())) != Z_OK) {
        throw std::bad_alloc();
    }
    data.resize(length);

    std::string header;
    append32(header, static_cast<std::uint32_t>(size.width));
    append32(header, static_cast<std::uint32_t>(size.height));
    header.append("\x08\x02\0\0\0", 5);  // 8 bits for each color, no alpha

    std::string file("\x89PNG\r\n\x1A\n", 8);
    appendChunk(file, "IHDR", header);
    appendChunk(file, "IDAT", data);
    appendChunk(file, "IEND", {});
    return file;
}

}  // namespace solidvnc::viewer
