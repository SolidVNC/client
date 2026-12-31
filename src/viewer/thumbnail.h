// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "solidvnc/base/framebuffer.h"

namespace solidvnc::viewer {

/** The size of a small picture in its file. */
inline constexpr Size kThumbnailSize{192, 108};

/**
 * Make a copy of a picture that fits in a different size. The proportions
 * stay the same, and the remaining area is black.
 * @param picture  The picture.
 * @param size     The size of the copy.
 */
Framebuffer fitPicture(const Framebuffer& picture, Size size);

/**
 * Keeps one small picture of the screen of each computer. Each picture is a
 * BMP file. Its name comes from the address of the computer.
 */
class ThumbnailStore {
public:
    /**
     * Select the directory.
     * @param directory  The UTF-8 path. save() makes the directory.
     */
    explicit ThumbnailStore(std::string directory) : directory_(std::move(directory)) {}

    /**
     * Save a small copy of a picture.
     * @param address  The address of the computer.
     * @param picture  The picture, in its full size.
     * @throws std::runtime_error  The program cannot write the file.
     */
    void save(std::string_view address, const Framebuffer& picture) const;

    /**
     * Get the picture of a computer.
     * @param address  The address of the computer.
     * @return The picture, or nothing if there is no correct file.
     */
    std::optional<Framebuffer> load(std::string_view address) const;

    /**
     * Delete the picture of a computer.
     * @param address  The address of the computer.
     */
    void remove(std::string_view address) const;

private:
    /**
     * Get the path of a picture.
     * @param address  The address of the computer.
     * @throws std::invalid_argument  The address is not correct.
     */
    std::string path(std::string_view address) const;

    std::string directory_;
};

/** Get the directory of the pictures for the user of this computer. */
std::string thumbnailDirectory();

}  // namespace solidvnc::viewer
