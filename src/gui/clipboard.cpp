// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/clipboard.h"

#include <cstring>

#include "gui/text.h"

namespace solidvnc::gui {
namespace {

#ifdef UNICODE
constexpr UINT kFormat = CF_UNICODETEXT;
#else
constexpr UINT kFormat = CF_TEXT;
#endif

/** Closes the clipboard at the end of a function. */
class OpenedClipboard {
public:
    /**
     * Open the clipboard. A different program can have it, thus this can fail.
     * @param owner  The window that asks.
     */
    explicit OpenedClipboard(CWnd& owner) : open_(owner.OpenClipboard()) {}
    ~OpenedClipboard() {
        if (open_) CloseClipboard();
    }
    OpenedClipboard(const OpenedClipboard&) = delete;
    OpenedClipboard& operator=(const OpenedClipboard&) = delete;

    /** Tell if the clipboard is open. */
    explicit operator bool() const noexcept { return open_ != FALSE; }

private:
    BOOL open_;
};

}  // namespace

std::optional<std::string> readClipboard(CWnd& owner) {
    if (!IsClipboardFormatAvailable(kFormat)) return std::nullopt;
    const OpenedClipboard clipboard(owner);
    if (!clipboard) return std::nullopt;
    const HGLOBAL data = GetClipboardData(kFormat);
    const auto* characters = data == nullptr ? nullptr : static_cast<const TCHAR*>(GlobalLock(data));
    if (characters == nullptr) return std::nullopt;
    CString text(characters);
    GlobalUnlock(data);
    text.Replace(_T("\r\n"), _T("\n"));
    return fromCString(text);
}

void writeClipboard(CWnd& owner, const std::string& text) {
    CString local = toCString(text);
    local.Replace(_T("\r\n"), _T("\n"));
    local.Replace(_T("\n"), _T("\r\n"));
    const std::size_t bytes = (static_cast<std::size_t>(local.GetLength()) + 1) * sizeof(TCHAR);
    const OpenedClipboard clipboard(owner);
    if (!clipboard) return;
    const HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (data == nullptr) return;
    std::memcpy(GlobalLock(data), static_cast<const TCHAR*>(local), bytes);
    GlobalUnlock(data);
    EmptyClipboard();
    // The system owns the memory only if the function does not fail.
    if (SetClipboardData(kFormat, data) == nullptr) GlobalFree(data);
}

}  // namespace solidvnc::gui
