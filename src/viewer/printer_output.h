// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <functional>
#include <memory>
#include <string>

#include "solidvnc/base/printing.h"

namespace solidvnc::viewer {

/**
 * Prints on the printer of this computer.
 *
 * Each system has a class that operates its printers. The functions can take
 * many seconds, thus only the thread of a PrintQueue calls them.
 */
class PrinterOutput {
public:
    PrinterOutput() = default;
    PrinterOutput(const PrinterOutput&) = delete;
    PrinterOutput& operator=(const PrinterOutput&) = delete;
    virtual ~PrinterOutput() = default;

    /** Get the properties of the usual printer of the user. The name is empty if there is none. */
    virtual Printer describe() = 0;

    /**
     * Give a file to the usual printer, and wait until the system has all of it.
     * @param path  The UTF-8 path of the file.
     * @param job   The settings. The format is one that describe() permits.
     * @throws std::runtime_error  The system did not accept the job. The message is for the user.
     */
    virtual void print(const std::string& path, const PrintJob& job) = 0;
};

/** Makes a PrinterOutput, or gives null if this computer cannot print. */
using PrinterFactory = std::function<std::unique_ptr<PrinterOutput>()>;

/** Get the printers of this computer, or null if this system has none that the program can use. */
std::unique_ptr<PrinterOutput> makePrinterOutput();

}  // namespace solidvnc::viewer
