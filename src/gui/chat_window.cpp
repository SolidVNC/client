// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/chat_window.h"

#include <utility>

#include "gui/resource.h"
#include "gui/text.h"
#include "solidvnc/base/feature.h"
#include "viewer/text_lines.h"

namespace solidvnc::gui {
namespace {

/** A character of MFC text has a maximum of 3 bytes in UTF-8. */
constexpr UINT kMaxCharacters = kMaxChat / 3;

}  // namespace

ChatWindow::ChatWindow(CWnd* parent, Send send) : SideWindow(IDD_CHAT, parent, _T("Chat")), send_(std::move(send)) {}

BOOL ChatWindow::OnInitDialog() {
    SideWindow::OnInitDialog();
    setFont(fonts_.heading, {IDC_CHAT_HEADING});
    setFont(fonts_.bold, {IDC_CHAT_LABEL});
    SendDlgItemMessage(IDC_CHAT_TEXT, EM_LIMITTEXT, kMaxCharacters, 0);
    return FALSE;
}

void ChatWindow::setAvailable(bool on) {
    available_ = on;
    if (m_hWnd != nullptr) update();
}

void ChatWindow::update() {
    SetDlgItemText(IDC_CHAT_LABEL, available_ ? _T("&Message") : _T("The other computer stopped the chat."));
    GetDlgItem(IDC_CHAT_TEXT)->EnableWindow(available_);
    GetDlgItem(IDOK)->EnableWindow(available_);
    const CString text = toCString(log_.text());
    SetDlgItemText(IDC_CHAT_HISTORY, text);
    // Show the last message.
    SendDlgItemMessage(IDC_CHAT_HISTORY, EM_SETSEL, text.GetLength(), text.GetLength());
    SendDlgItemMessage(IDC_CHAT_HISTORY, EM_SCROLLCARET);
}

int ChatWindow::firstControl() const { return IDC_CHAT_TEXT; }

void ChatWindow::add(const std::string& computer, const std::string& who, const std::string& text) {
    log_.add(fromCString(CTime::GetCurrentTime().Format(_T("%H:%M"))), who, text);
    openQuietly(computer);
}

void ChatWindow::OnOK() {
    const std::string typed = controlText(*this, IDC_CHAT_TEXT);
    const std::string text(viewer::trim(typed));
    if (!available_ || text.empty()) return;
    SetDlgItemText(IDC_CHAT_TEXT, _T(""));
    send_(text);
}

}  // namespace solidvnc::gui
