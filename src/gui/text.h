// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <afxwin.h>

#include <string>

#include "viewer/unicode.h"

namespace solidvnc::gui {

/**
 * Change UTF-8 text to MFC text.
 * @param text  The UTF-8 text.
 */
inline CString toCString(const std::string& text) {
    return CString(CStringW(viewer::utf8ToWide(text).c_str()));
}

/**
 * Change MFC text to UTF-8.
 * @param text  The MFC text.
 */
inline std::string fromCString(const CString& text) {
    const CStringW wide(text);
    return viewer::wideToUtf8(std::wstring_view(wide, static_cast<std::size_t>(wide.GetLength())));
}

/**
 * Get the text of a control as UTF-8.
 * @param window   The dialog.
 * @param control  The number of the control.
 */
inline std::string controlText(const CWnd& window, int control) {
    CString text;
    window.GetDlgItemText(control, text);
    return fromCString(text);
}

}  // namespace solidvnc::gui
