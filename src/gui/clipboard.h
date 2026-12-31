// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <afxwin.h>

#include <optional>
#include <string>

namespace solidvnc::gui {

/**
 * Get the text of the local clipboard.
 * @param owner  The window that asks.
 * @return The UTF-8 text with LF line ends, or nothing if there is no text.
 */
std::optional<std::string> readClipboard(CWnd& owner);

/**
 * Put text in the local clipboard.
 * @param owner  The window that asks.
 * @param text   The UTF-8 text with LF line ends.
 */
void writeClipboard(CWnd& owner, const std::string& text);

}  // namespace solidvnc::gui
