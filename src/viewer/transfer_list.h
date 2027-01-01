// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <string>
#include <vector>

#include "solidvnc/files/file_exchange.h"

namespace solidvnc::viewer {

/**
 * Tell if a transfer continues, or can start.
 * @param transfer  The transfer.
 */
bool isPending(const FileTransfer& transfer);

/**
 * Get the condition of a transfer for the user, for example "45% of 12.3 MB".
 * @param transfer  The transfer.
 */
std::string transferStatus(const FileTransfer& transfer);

/**
 * Count the files for the user, for example "Complete files: 3 of 120".
 * @param transfers  The transfers.
 */
std::string transferSummary(const std::vector<FileTransfer>& transfers);

/** The maximum number of waiting files that shownTransfers() gives. */
inline constexpr int kMaxShownWaiting = 100;

/**
 * Remove most of the waiting files from a list. A large folder can have
 * more files than a window can show.
 * @param transfers  The transfers.
 */
std::vector<FileTransfer> shownTransfers(std::vector<FileTransfer> transfers);

}  // namespace solidvnc::viewer
