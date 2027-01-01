// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/thumbnail.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <stdexcept>

#include "solidvnc/base/endpoint.h"
#include "solidvnc/base/files.h"
#include "viewer/scaler.h"
#include "viewer/server_address.h"
#include "viewer/server_trust.h"

namespace solidvnc::viewer {
namespace {

constexpr std::size_t kHeaderSize = 54;
constexpr std::size_t kRowSize = kThumbnailSize.width * 3;
constexpr std::size_t kFileSize = kHeaderSize + kRowSize * kThumbnailSize.height;
static_assert(kRowSize % 4 == 0, "A row of a BMP file has a multiple of 4 bytes.");

/** Make the header of a BMP file with 24 bits for each pixel. All pictures have the same one. */
std::string bmpHeader() {
    std::string header = "BM";
    const auto add = [&header](std::uint32_t value, int bytes) {
        for (int i = 0; i < bytes; ++i) header.push_back(static_cast<char>(value >> (8 * i) & 0xFF));
    };
    add(kFileSize, 4);
    add(0, 4);
    add(kHeaderSize, 4);  // The position of the pixels
    add(40, 4);           // The size of the second header
    add(kThumbnailSize.width, 4);
    add(kThumbnailSize.height, 4);
    add(1, 2);
    add(24, 2);
    header.resize(kHeaderSize, '\0');
    return header;
}

/**
 * Get the position of a row in a BMP file. The last row comes first.
 * @param y  The row.
 */
constexpr std::size_t rowPosition(int y) {
    return kHeaderSize + kRowSize * static_cast<std::size_t>(kThumbnailSize.height - 1 - y);
}

}  // namespace

Framebuffer fitPicture(const Framebuffer& picture, Size size) {
    Framebuffer result;
    result.resize(size);
    const Size from = picture.size();
    if (from.width <= 0 || from.height <= 0) return result;
    Size part = size;
    if (from.width * size.height > size.width * from.height) {
        part.height = std::max(1, size.width * from.height / from.width);
    } else {
        part.width = std::max(1, size.height * from.width / from.height);
    }
    Scaler scaler;
    scaler.setSizes(from, part);
    scaler.draw(picture, {0, 0, part.width, part.height});
    const int left = (size.width - part.width) / 2;
    const int top = (size.height - part.height) / 2;
    for (int y = 0; y < part.height; ++y) {
        std::copy_n(scaler.result().row(y), part.width, result.row(top + y) + left);
    }
    return result;
}

void ThumbnailStore::save(std::string_view address, const Framebuffer& picture) const {
    const std::string target = path(address);
    const Framebuffer small = fitPicture(picture, kThumbnailSize);
    std::string file = bmpHeader();
    file.resize(kFileSize);
    for (int y = 0; y < kThumbnailSize.height; ++y) {
        char* out = file.data() + rowPosition(y);
        for (int x = 0; x < kThumbnailSize.width; ++x) {
            const Pixel pixel = small.row(y)[x];
            for (const int shift : {0, 8, 16}) *out++ = static_cast<char>(pixel >> shift & 0xFF);
        }
    }
    makeDirectory(directory_);
    writeFile(target, file);
}

std::optional<Framebuffer> ThumbnailStore::load(std::string_view address) const {
    std::optional<std::string> file;
    try {
        file = readFile(path(address));
    } catch (const std::invalid_argument&) {
        return std::nullopt;  // A person can write a wrong address in the list.
    }
    if (!file || file->size() != kFileSize || !file->starts_with(bmpHeader())) return std::nullopt;
    Framebuffer picture;
    picture.resize(kThumbnailSize);
    for (int y = 0; y < kThumbnailSize.height; ++y) {
        const char* in = file->data() + rowPosition(y);
        for (int x = 0; x < kThumbnailSize.width; ++x) {
            Pixel pixel = 0;
            for (const int shift : {0, 8, 16}) pixel |= static_cast<Pixel>(static_cast<std::uint8_t>(*in++)) << shift;
            picture.row(y)[x] = pixel;
        }
    }
    return picture;
}

void ThumbnailStore::remove(std::string_view address) const {
    try {
        removeFile(path(address));
    } catch (const std::invalid_argument&) {
        // There is no picture for a wrong address.
    }
}

std::string ThumbnailStore::path(std::string_view address) const {
    // An address can have characters that a file name cannot have. Thus use a
    // number that comes from it (FNV-1a).
    std::uint64_t number = 0xCBF29CE484222325;
    for (const char c : serverName(parseServerAddress(address).endpoint)) {
        number = (number ^ static_cast<std::uint8_t>(c)) * 0x100000001B3;
    }
    char name[24];
    std::snprintf(name, sizeof name, "%08lx%08lx.bmp", static_cast<unsigned long>(number >> 32),
                  static_cast<unsigned long>(number & 0xFFFFFFFF));
    return joinPath(directory_, name);
}

std::string thumbnailDirectory() { return joinPath(settingsDirectory(), "thumbnails"); }

}  // namespace solidvnc::viewer
