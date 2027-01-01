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

ChatWindow::ChatWindow(CWnd* parent, Send send)
    : StyledDialog(IDD_CHAT, parent), parent_(parent), send_(std::move(send)) {}

void ChatWindow::create(const std::string& computer) {
    if (m_hWnd == nullptr && !createModeless(parent_)) AfxThrowResourceException();
    SetWindowText(_T("Chat - ") + toCString(computer));
}

BOOL ChatWindow::OnInitDialog() {
    StyledDialog::OnInitDialog();
    setFont(fonts_.heading, {IDC_CHAT_HEADING});
    setFont(fonts_.bold, {IDC_CHAT_LABEL});
    SendDlgItemMessage(IDC_CHAT_TEXT, EM_LIMITTEXT, kMaxCharacters, 0);
    updateControls();
    showMessages();
    return FALSE;  // A message must not take the keyboard. open() sets the focus.
}

void ChatWindow::setAvailable(bool on) {
    available_ = on;
    if (m_hWnd != nullptr) updateControls();
}

void ChatWindow::updateControls() {
    SetDlgItemText(IDC_CHAT_LABEL, available_ ? _T("&Message") : _T("The other computer stopped the chat."));
    GetDlgItem(IDC_CHAT_TEXT)->EnableWindow(available_);
    GetDlgItem(IDOK)->EnableWindow(available_);
}

void ChatWindow::open(const std::string& computer) {
    create(computer);
    ShowWindow(SW_SHOW);
    SetActiveWindow();
    GetDlgItem(IDC_CHAT_TEXT)->SetFocus();
}

void ChatWindow::add(const std::string& computer, const std::string& who, const std::string& text) {
    create(computer);
    log_.add(fromCString(CTime::GetCurrentTime().Format(_T("%H:%M"))), who, text);
    showMessages();
    if (!IsWindowVisible()) ShowWindow(SW_SHOWNOACTIVATE);
    if (GetActiveWindow() != this) FlashWindow(TRUE);
}

void ChatWindow::showMessages() {
    const CString text = toCString(log_.text());
    SetDlgItemText(IDC_CHAT_HISTORY, text);
    SendDlgItemMessage(IDC_CHAT_HISTORY, EM_SETSEL, text.GetLength(), text.GetLength());
    SendDlgItemMessage(IDC_CHAT_HISTORY, EM_SCROLLCARET);
}

void ChatWindow::OnOK() {
    const std::string typed = controlText(*this, IDC_CHAT_TEXT);
    const std::string text(viewer::trim(typed));
    if (!available_ || text.empty()) return;
    SetDlgItemText(IDC_CHAT_TEXT, _T(""));
    send_(text);
}

void ChatWindow::OnCancel() { ShowWindow(SW_HIDE); }

}  // namespace solidvnc::gui
