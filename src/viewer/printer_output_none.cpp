// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
// This system has no printers that the program can use.
#include "viewer/printer_output.h"

namespace solidvnc::viewer {

std::unique_ptr<PrinterOutput> makePrinterOutput() { return nullptr; }

}  // namespace solidvnc::viewer
