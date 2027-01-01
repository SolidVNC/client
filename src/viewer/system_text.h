// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <windows.h>

#include <algorithm>
#include <string>

#include "viewer/unicode.h"

/** Changes text for the functions of Windows. Windows 95 uses its code page, and the other versions use UTF-16. */
namespace solidvnc::viewer {

using SystemText = std::basic_string<TCHAR>;

/**
 * Change UTF-8 text to the text of the system functions.
 * @param text  The UTF-8 text.
 */
inline SystemText systemText(const std::string& text) {
    std::wstring wide = utf8ToWide(text);
#ifdef UNICODE
    return wide;
#else
    std::string result(wide.size() * 2, '\0');
    const int length = WideCharToMultiByte(CP_ACP, 0, wide.data(), static_cast<int>(wide.size()), result.data(),
                                           static_cast<int>(result.size()), nullptr, nullptr);
    result.resize(static_cast<std::size_t>(std::max(length, 0)));
    return result;
#endif
}

/**
 * Change the text of the system functions to UTF-8.
 * @param text  The text.
 */
inline std::string fromSystemText(const SystemText& text) {
#ifdef UNICODE
    return wideToUtf8(text);
#else
    std::wstring wide(text.size(), L'\0');
    const int length = MultiByteToWideChar(CP_ACP, 0, text.data(), static_cast<int>(text.size()), wide.data(),
                                           static_cast<int>(wide.size()));
    wide.resize(static_cast<std::size_t>(std::max(length, 0)));
    return wideToUtf8(wide);
#endif
}

}  // namespace solidvnc::viewer
