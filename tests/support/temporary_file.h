// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <cstdio>
#include <string>
#include <utility>

/** A file that goes away at the end of a test. */
struct TemporaryFile {
    std::string path;

    /**
     * Keep the name, and delete an old file.
     * @param name  The name in the current directory.
     */
    explicit TemporaryFile(std::string name) : path(std::move(name)) { std::remove(path.c_str()); }
    ~TemporaryFile() { std::remove(path.c_str()); }
};
