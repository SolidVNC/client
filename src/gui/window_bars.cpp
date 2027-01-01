// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/window_bars.h"

#include <algorithm>

#include "gui/resource.h"
#include "gui/text.h"
#include "viewer/text_lines.h"

namespace solidvnc::gui {
namespace {

constexpr COLORREF kNoticeBackground = RGB(176, 0, 32);
constexpr COLORREF kNoticeText = RGB(255, 255, 255);

/** The speeds that the user can select. */
constexpr struct {
    double speed;
    const TCHAR* text;
} kSpeeds[] = {{0.5, _T("0.5 x")}, {1, _T("1 x")}, {2, _T("2 x")}, {4, _T("4 x")}, {16, _T("16 x")}};
constexpr int kUsualSpeed = 1;  ///< The index in kSpeeds.

/**
 * Move a control to the left or the right, or change its width.
 * @param bar      The window of the control.
 * @param control  The number of the control.
 * @param left     The new left side.
 * @param width    The new width, or -1 to keep it.
 */
void place(CWnd& bar, int control, int left, int width = -1) {
    CWnd* const window = bar.GetDlgItem(control);
    CRect area;
    window->GetWindowRect(area);
    bar.ScreenToClient(area);
    window->MoveWindow(left, area.top, width < 0 ? area.Width() : width, area.Height());
}

/**
 * Get the width of a control.
 * @param bar      The window of the control.
 * @param control  The number of the control.
 */
int widthOf(const CWnd& bar, int control) {
    CRect area;
    bar.GetDlgItem(control)->GetWindowRect(area);
    return area.Width();
}

}  // namespace

BEGIN_MESSAGE_MAP(WindowBar, CDialogBar)
    ON_WM_SIZE()
END_MESSAGE_MAP()

void WindowBar::show(bool on) {
    if (m_hWnd == nullptr) {
        if (!on) return;
        // Windows gives the keyboard to the first control of a new bar.
        CWnd* const keyboard = GetFocus();
        if (!Create(&frame_, resource_, style_, resource_)) AfxThrowResourceException();
        if (keyboard != nullptr) keyboard->SetFocus();
        onCreated();
    }
    frame_.ShowControlBar(this, on, FALSE);
}

void WindowBar::OnSize(UINT type, int width, int height) {
    CDialogBar::OnSize(type, width, height);
    if (width > 0) arrange(width);
}

// --- NoticeBar ---

BEGIN_MESSAGE_MAP(NoticeBar, WindowBar)
    ON_WM_CTLCOLOR()
    ON_WM_ERASEBKGND()
END_MESSAGE_MAP()

NoticeBar::NoticeBar(CFrameWnd& frame) : WindowBar(frame, IDD_NOTICE_BAR, CBRS_TOP), background_(kNoticeBackground) {}

void NoticeBar::setRecording(bool here, bool there) {
    show(here || there);
    if (!here && !there) return;
    SetDlgItemText(IDC_NOTICE, here && there ? _T("You and the other computer record this session.")
                               : here        ? _T("You record this session.")
                                             : _T("The other computer records this session."));
}

void NoticeBar::arrange(int width) {
    if (GetDlgItem(IDC_NOTICE) != nullptr) place(*this, IDC_NOTICE, 0, width);
    Invalidate();
}

HBRUSH NoticeBar::OnCtlColor(CDC* dc, CWnd*, UINT) {
    dc->SetTextColor(kNoticeText);
    dc->SetBkColor(kNoticeBackground);
    return background_;
}

BOOL NoticeBar::OnEraseBkgnd(CDC* dc) {
    CRect area;
    GetClientRect(area);
    dc->FillRect(area, &background_);
    return TRUE;
}

// --- PlayerBar ---

BEGIN_MESSAGE_MAP(PlayerBar, WindowBar)
    ON_BN_CLICKED(IDC_PLAYER_PAUSE, OnPause)
    ON_CBN_SELCHANGE(IDC_PLAYER_SPEED, OnSpeed)
    ON_WM_HSCROLL()
END_MESSAGE_MAP()

PlayerBar::PlayerBar(CFrameWnd& frame) : WindowBar(frame, IDD_PLAYER_BAR, CBRS_BOTTOM) {}

void PlayerBar::onCreated() {
    slider_.SubclassDlgItem(IDC_PLAYER_POSITION, this);
    slider_.SetLineSize(1000);
    slider_.SetPageSize(10000);
    auto* const speeds = static_cast<CComboBox*>(GetDlgItem(IDC_PLAYER_SPEED));
    for (const auto& item : kSpeeds) speeds->AddString(item.text);
    speeds->SetCurSel(kUsualSpeed);
}

void PlayerBar::arrange(int width) {
    if (slider_.m_hWnd == nullptr) return;
    CRect pause;
    GetDlgItem(IDC_PLAYER_PAUSE)->GetWindowRect(pause);
    ScreenToClient(pause);
    const int space = pause.left;
    const int speed = width - space - widthOf(*this, IDC_PLAYER_SPEED);
    const int time = speed - space - widthOf(*this, IDC_PLAYER_TIME);
    const int slider = pause.right + space;
    place(*this, IDC_PLAYER_SPEED, speed);
    place(*this, IDC_PLAYER_TIME, time);
    place(*this, IDC_PLAYER_POSITION, slider, std::max(time - space - slider, 0));
}

void PlayerBar::update() {
    const auto state = connection_ == nullptr ? std::nullopt : connection_->playback();
    if (!state || slider_.m_hWnd == nullptr) return;
    const int duration = static_cast<int>(state->duration);
    const int position = static_cast<int>(state->position);
    if (slider_.GetRangeMax() != duration) slider_.SetRange(0, duration, TRUE);
    // Do not move the slider away from the mouse.
    if (GetCapture() != &slider_ && slider_.GetPos() != position) slider_.SetPos(position);
    const CString time = toCString(viewer::timeText(state->position) + " / " + viewer::timeText(state->duration));
    CString old;
    GetDlgItemText(IDC_PLAYER_TIME, old);
    if (old != time) SetDlgItemText(IDC_PLAYER_TIME, time);
}

void PlayerBar::togglePause() {
    const auto state = connection_ == nullptr ? std::nullopt : connection_->playback();
    if (!state) return;
    connection_->pause(!state->paused);
    SetDlgItemText(IDC_PLAYER_PAUSE, state->paused ? _T("&Pause") : _T("&Play"));
}

void PlayerBar::skip(int milliseconds) {
    const auto state = connection_ == nullptr ? std::nullopt : connection_->playback();
    if (!state) return;
    connection_->seek(static_cast<std::uint32_t>(std::max<std::int64_t>(std::int64_t{state->position} + milliseconds, 0)));
    update();
}

void PlayerBar::OnPause() { togglePause(); }

void PlayerBar::OnSpeed() {
    const int selected = static_cast<CComboBox*>(GetDlgItem(IDC_PLAYER_SPEED))->GetCurSel();
    if (connection_ != nullptr && selected >= 0) connection_->setSpeed(kSpeeds[selected].speed);
}

void PlayerBar::OnHScroll(UINT, UINT, CScrollBar*) {
    if (connection_ != nullptr) connection_->seek(static_cast<std::uint32_t>(slider_.GetPos()));
}

}  // namespace solidvnc::gui
