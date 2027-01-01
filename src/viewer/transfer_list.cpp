// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/transfer_list.h"

#include <algorithm>
#include <cstdio>

namespace solidvnc::viewer {
namespace {

/**
 * Write a number of bytes for the user.
 * @param size  The number.
 */
std::string sizeText(std::uint64_t size) {
    if (size < 1000) return std::to_string(size) + " bytes";
    double value = static_cast<double>(size) / 1000;
    const char* unit = "KB";
    for (const char* const next : {"MB", "GB", "TB"}) {
        if (value < 999.95) break;
        value /= 1000;
        unit = next;
    }
    char text[32];
    std::snprintf(text, sizeof text, "%.1f %s", value, unit);
    return text;
}

/**
 * Get the cause of a stop for the user.
 * @param reason  The cause.
 */
const char* stopText(FileStop reason) {
    switch (reason) {
        case FileStop::Cancelled: return "Stopped";
        case FileStop::Refused: return "Refused";
        case FileStop::NoAccess: return "No access to the file";
        case FileStop::DiskFull: return "The disk is full";
        case FileStop::Interrupted: return "Interrupted. Send it again to continue.";
        default: return "Failed";
    }
}

}  // namespace

bool isPending(const FileTransfer& transfer) {
    return transfer.step != TransferStep::Done && transfer.step != TransferStep::Stopped;
}

std::string transferStatus(const FileTransfer& transfer) {
    switch (transfer.step) {
        case TransferStep::Waiting: return "Waiting";
        case TransferStep::Question: return "Accept it? " + sizeText(transfer.size);
        case TransferStep::Active: {
            const double part = transfer.size == 0 ? 1 : static_cast<double>(transfer.position) /
                                                             static_cast<double>(transfer.size);
            return std::to_string(static_cast<int>(part * 100)) + "% of " + sizeText(transfer.size);
        }
        case TransferStep::Done:
            if (transfer.print) return "Received";
            return transfer.outgoing ? "Sent" : "Saved";
        default: return stopText(transfer.reason);
    }
}

std::string transferSummary(const std::vector<FileTransfer>& transfers) {
    if (transfers.empty()) return "There are no files.";
    const auto done = std::ranges::count(transfers, TransferStep::Done, &FileTransfer::step);
    return "Complete files: " + std::to_string(done) + " of " + std::to_string(transfers.size());
}

std::vector<FileTransfer> shownTransfers(std::vector<FileTransfer> transfers) {
    int waiting = 0;
    std::erase_if(transfers, [&](const FileTransfer& item) {
        return item.step == TransferStep::Waiting && ++waiting > kMaxShownWaiting;
    });
    return transfers;
}

}  // namespace solidvnc::viewer
