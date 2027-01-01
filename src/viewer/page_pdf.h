// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include "solidvnc/base/stream.h"

namespace solidvnc::viewer {

/**
 * Change the page images of a print job to a PDF file, because all CUPS
 * systems can print PDF. The pixels do not change. The function keeps only
 * one row in memory.
 * @param in   The file with the format PrintFormat::PageImages.
 * @param out  The destination. After an exception, its data is not complete.
 * @return The number of pages. It can be 0.
 * @throws Error               The data is not correct.
 * @throws std::runtime_error  A file had a failure.
 */
int convertToPdf(InputStream& in, OutputStream& out);

}  // namespace solidvnc::viewer
