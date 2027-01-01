// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/sign_in_dialogs.h"

#include <algorithm>

#include "gui/clipboard.h"
#include "gui/dialogs.h"
#include "gui/text.h"
#include "viewer/single_sign_on.h"
#include "viewer/text_lines.h"

namespace solidvnc::gui {
namespace {

/** The longest answer in characters. Each one has up to 4 bytes. */
constexpr UINT kMaxCharacters = kMaxAnswer / 4;

/** The height of a text of the server in lines. A longer text gets a scroll bar. */
constexpr int kMaxLines = 6;

}  // namespace

// --- RowDialog ---

CRect RowDialog::areaOf(int control) const {
    CRect area;
    GetDlgItem(control)->GetWindowRect(area);
    ScreenToClient(area);
    return area;
}

void RowDialog::moveDown(std::initializer_list<int> controls, int space) {
    for (const int control : controls) {
        CRect area = areaOf(control);
        area.OffsetRect(0, space);
        GetDlgItem(control)->MoveWindow(area);
    }
    CRect window;
    GetWindowRect(window);
    SetWindowPos(nullptr, 0, 0, window.Width(), window.Height() + space, SWP_NOMOVE | SWP_NOZORDER);
    CenterWindow();  // MFC does not center a window that changed its size.
}

CRect RowDialog::pixels(CRect area) const {
    ::MapDialogRect(m_hWnd, area);
    return area;
}

// --- PasswordDialog ---

BEGIN_MESSAGE_MAP(PasswordDialog, RowDialog)
    ON_CONTROL_RANGE(BN_CLICKED, IDC_SERVICE_FIRST, IDC_SERVICE_LAST, OnService)
END_MESSAGE_MAP()

BOOL PasswordDialog::OnInitDialog() {
    StyledDialog::OnInitDialog();
    setFont(fonts_.bold, {IDC_SECURITY_LABEL});
    const bool safe = request_.security.encryptionBits > 0;
    icon_.attach(IDC_SECURITY_ICON, this, safe ? Icon::Lock : Icon::Warning, securityColor(request_.security));
    SetDlgItemText(IDC_SECURITY_LABEL, securityTitle(request_.security));
    SetDlgItemText(IDC_SECURITY, securityText(request_.security));
    const bool userName = request_.needsUserName && request_.acceptsPassword;
    // An old VNC server wants only a password.
    if (!userName) {
        const int space = areaOf(IDC_PASSWORD).top - areaOf(IDC_USER_NAME).top;
        for (const int control : {IDC_USER_NAME, IDC_USER_NAME_LABEL}) GetDlgItem(control)->ShowWindow(SW_HIDE);
        moveDown({IDC_PASSWORD, IDC_PASSWORD_LABEL, IDOK, IDCANCEL}, -space);
    }
    if (!request_.acceptsPassword) {
        const int space = areaOf(IDOK).top - areaOf(IDC_PASSWORD).top;
        for (const int control : {IDC_PASSWORD, IDC_PASSWORD_LABEL, IDOK}) GetDlgItem(control)->ShowWindow(SW_HIDE);
        moveDown({IDCANCEL}, -space);
    }
    addServices();
    if (request_.acceptsPassword) GotoDlgCtrl(GetDlgItem(userName ? IDC_USER_NAME : IDC_PASSWORD));
    else GotoDlgCtrl(buttons_.front().get());
    return FALSE;  // The focus is already correct.
}

void PasswordDialog::addServices() {
    CRect area = pixels({32, 47, 238, 61});
    const int step = pixels({0, 0, 0, 18}).bottom;
    const std::size_t count =
        std::min<std::size_t>(request_.tokens.size(), IDC_SERVICE_LAST - IDC_SERVICE_FIRST + 1);
    if (count == 0) return;
    moveDown({IDC_USER_NAME, IDC_USER_NAME_LABEL, IDC_PASSWORD, IDC_PASSWORD_LABEL, IDOK, IDCANCEL},
             static_cast<int>(count) * step);
    const CWnd* before = GetDlgItem(IDC_SECURITY);
    for (std::size_t i = 0; i < count; ++i) {
        const CString text = toCString("Sign in with " + viewer::serviceName(request_.tokens[i].issuer) + "...");
        auto button = std::make_unique<CButton>();
        button->Create(text, WS_CHILD | WS_VISIBLE | WS_TABSTOP, area, this, IDC_SERVICE_FIRST + static_cast<UINT>(i));
        button->SetFont(&fonts_.text);
        // The Tab key uses the sequence of the windows.
        button->SetWindowPos(before, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        before = button.get();
        buttons_.push_back(std::move(button));
        area.OffsetRect(0, step);
    }
}

void PasswordDialog::OnService(UINT control) {
    service_ = request_.tokens[control - IDC_SERVICE_FIRST];
    EndDialog(IDOK);
}

void PasswordDialog::OnOK() {
    // Without a password, the Return key has no function.
    if (!request_.acceptsPassword) return;
    credentials_.userName = controlText(*this, IDC_USER_NAME);
    credentials_.password = controlText(*this, IDC_PASSWORD);
    SetDlgItemText(IDC_PASSWORD, _T(""));
    CDialog::OnOK();
}

// --- BrowserDialog ---

BEGIN_MESSAGE_MAP(BrowserDialog, StyledDialog)
    ON_BN_CLICKED(IDC_BROWSER_OPEN, OnOpenPage)
    ON_BN_CLICKED(IDC_BROWSER_COPY, OnCopyAddress)
END_MESSAGE_MAP()

BOOL BrowserDialog::OnInitDialog() {
    StyledDialog::OnInitDialog();
    setFont(fonts_.bold, {IDC_BROWSER_LABEL});
    setFont(fonts_.link, {IDC_BROWSER_OPEN, IDC_BROWSER_COPY});
    icon_.attach(IDC_BROWSER_ICON, this, Icon::Person);
    SetDlgItemText(IDC_BROWSER_LABEL, toCString("Sign in with " + service_));
    openPage_.SubclassDlgItem(IDC_BROWSER_OPEN, this);
    openPage_.fitToText();
    copyAddress_.SubclassDlgItem(IDC_BROWSER_COPY, this);
    copyAddress_.fitToText();
    OnOpenPage();
    return TRUE;
}

void BrowserDialog::OnOpenPage() {
    // A result up to 32 is an error.
    const auto result =
        reinterpret_cast<INT_PTR>(ShellExecute(m_hWnd, _T("open"), toCString(address_), nullptr, nullptr, SW_SHOWNORMAL));
    if (result > 32) return;
    SetDlgItemText(IDC_BROWSER_TEXT, _T("SolidVNC cannot open your web browser. Copy the address, and open it in a web ")
                                     _T("browser on this computer."));
}

void BrowserDialog::OnCopyAddress() { writeClipboard(*this, address_); }

// --- QuestionsDialog ---

BOOL QuestionsDialog::OnInitDialog() {
    StyledDialog::OnInitDialog();
    setFont(fonts_.bold, {IDC_QUESTIONS_LABEL});
    icon_.attach(IDC_QUESTIONS_ICON, this, Icon::Person);
    SetDlgItemText(IDC_QUESTIONS_LABEL, toCString(computer_));
    if (request_.questions.empty()) SetDlgItemText(IDOK, _T("Continue"));

    const int space = pixels({0, 0, 0, 4}).bottom;
    const int fieldHeight = pixels({0, 0, 0, 13}).bottom;
    CRect area = pixels({32, 45, 238, 45});
    const int start = area.top;
    if (!request_.text.empty()) {
        addText(request_.text, area);
        area.OffsetRect(0, area.Height() + space);
    }
    for (const SignInQuestion& question : request_.questions) {
        addText(question.text, area);
        area.top = area.bottom + space / 2;
        area.bottom = area.top + fieldHeight;
        const DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | (question.secret ? ES_PASSWORD : 0);
        auto field = std::make_unique<CEdit>();
        field->CreateEx(WS_EX_CLIENTEDGE, _T("EDIT"), nullptr, style, area, this, 0);
        field->SetFont(&fonts_.text);
        field->LimitText(kMaxCharacters);
        fields_.push_back(std::move(field));
        area.OffsetRect(0, fieldHeight + space);
    }
    moveDown({IDOK, IDCANCEL}, area.top - start);
    // The Tab key uses the sequence of the windows.
    for (const int button : {IDOK, IDCANCEL}) {
        GetDlgItem(button)->SetWindowPos(&CWnd::wndBottom, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    GotoDlgCtrl(fields_.empty() ? GetDlgItem(IDOK) : fields_.front().get());
    return FALSE;  // The focus is already correct.
}

void QuestionsDialog::addText(const std::string& text, CRect& area) {
    const CString shown = toCString(viewer::printableLines(text, "\r\n"));
    CRect needed(0, 0, area.Width(), 0);
    TEXTMETRIC metrics{};
    {
        CClientDC dc(this);
        CFont* const old = dc.SelectObject(&fonts_.text);
        dc.DrawText(shown, needed, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL);
        dc.GetTextMetrics(&metrics);
        dc.SelectObject(old);
    }
    const int highest = metrics.tmHeight * kMaxLines;
    const bool large = needed.Height() > highest;
    area.bottom = area.top + std::min<int>(needed.Height(), highest);
    const DWORD style = WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | (large ? WS_VSCROLL | WS_TABSTOP : 0);
    auto view = std::make_unique<CEdit>();
    view->Create(style, area, this, 0);
    view->SetFont(&fonts_.text);
    view->SetMargins(0, 0);
    view->SetWindowText(shown);
    texts_.push_back(std::move(view));
}

void QuestionsDialog::OnOK() {
    for (const auto& field : fields_) {
        CString text;
        field->GetWindowText(text);
        answers_.push_back(fromCString(text));
        field->SetWindowText(_T(""));
    }
    CDialog::OnOK();
}

}  // namespace solidvnc::gui
