// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/side_window.h"

#include "gui/text.h"

namespace solidvnc::gui {

SideWindow::SideWindow(UINT resource, CWnd* parent, const TCHAR* title)
    : StyledDialog(resource, parent), parent_(parent), title_(title) {}

BOOL SideWindow::OnInitDialog() {
    StyledDialog::OnInitDialog();
    return FALSE;
}

void SideWindow::create(const std::string& computer) {
    if (m_hWnd == nullptr && !createModeless(parent_)) AfxThrowResourceException();
    SetWindowText(title_ + (_T(" - ") + toCString(computer)));
    update();
}

void SideWindow::open(const std::string& computer) {
    create(computer);
    // On Linux and macOS, only a window that appears gets the keyboard from the system.
    if (GetActiveWindow() != this) ShowWindow(SW_HIDE);
    ShowWindow(SW_SHOW);
    SetActiveWindow();
    GetDlgItem(firstControl())->SetFocus();
}

void SideWindow::openQuietly(const std::string& computer) {
    create(computer);
    if (!IsWindowVisible()) ShowWindow(SW_SHOWNOACTIVATE);
    if (GetActiveWindow() != this) FlashWindow(TRUE);
}

void SideWindow::OnCancel() { ShowWindow(SW_HIDE); }

}  // namespace solidvnc::gui
