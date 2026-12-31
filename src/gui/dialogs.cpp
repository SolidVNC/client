// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/dialogs.h"

#include "gui/text.h"
#include "solidvnc/base/endpoint.h"
#include "viewer/files.h"

namespace solidvnc::gui {
namespace {

/**
 * Get a sentence about the safety of a connection.
 * @param security  The security method.
 */
CString securityText(const SecurityInfo& security) {
    CString text;
    if (security.encryptionBits > 0) {
        text.Format(_T("The connection has %d-bit encryption."), security.encryptionBits);
        if (!security.identified) text += _T(" The server does not show who it is.");
    } else {
        text = _T("The connection is not encrypted. Other people on the network can see your keys ")
               _T("and the screen.");
    }
    return text;
}

}  // namespace

BOOL PasswordDialog::OnInitDialog() {
    CDialog::OnInitDialog();
    SetDlgItemText(IDC_SECURITY, securityText(request_.security));
    // An old VNC server wants only a password.
    for (const int control : {IDC_USER_NAME, IDC_USER_NAME_LABEL}) {
        GetDlgItem(control)->ShowWindow(request_.needsUserName ? SW_SHOW : SW_HIDE);
    }
    GetDlgItem(request_.needsUserName ? IDC_USER_NAME : IDC_PASSWORD)->SetFocus();
    return FALSE;  // The focus is already correct.
}

void PasswordDialog::OnOK() {
    credentials_.userName = controlText(*this, IDC_USER_NAME);
    credentials_.password = controlText(*this, IDC_PASSWORD);
    SetDlgItemText(IDC_PASSWORD, _T(""));
    CDialog::OnOK();
}

BOOL IdentityDialog::OnInitDialog() {
    CDialog::OnInitDialog();
    const bool isNew = question_ == viewer::TrustQuestion::New;
    auto* icon = static_cast<CStatic*>(GetDlgItem(IDC_IDENTITY_ICON));
    icon->SetIcon(::LoadIcon(nullptr, isNew ? IDI_QUESTION : IDI_WARNING));
    SetDlgItemText(IDC_IDENTITY_TEXT, toCString(viewer::trustText(question_)));
    SetDlgItemText(IDC_IDENTITY_COMPUTER, toCString(computer_));
    const bool missing = question_ == viewer::TrustQuestion::Missing;
    SetDlgItemText(IDC_CATCHPHRASE, toCString(missing ? "None" : identity_.catchphrase));
    SetDlgItemText(IDC_FINGERPRINT, toCString(missing ? "None" : identity_.fingerprint));
    return TRUE;
}

BOOL AboutDialog::OnInitDialog() {
    CDialog::OnInitDialog();
    SetDlgItemText(IDC_VERSION_TEXT, toCString("SolidVNC " SOLIDVNC_VERSION));
    return TRUE;
}

void OptionsPage::exchangeCheck(CDataExchange* exchange, int control, bool& value) {
    int checked = value ? BST_CHECKED : BST_UNCHECKED;
    DDX_Check(exchange, control, checked);
    value = checked == BST_CHECKED;
}

void DisplayPage::DoDataExchange(CDataExchange* exchange) {
    CPropertyPage::DoDataExchange(exchange);
    int mode = static_cast<int>(options_.scaling);
    DDX_Radio(exchange, IDC_SCALE_FIT, mode);
    options_.scaling = static_cast<viewer::ScaleMode>(mode);
    exchangeCheck(exchange, IDC_FULL_SCREEN, options_.fullScreen);
}

BEGIN_MESSAGE_MAP(ConnectionPage, OptionsPage)
    ON_BN_CLICKED(IDC_CLEAR_RECENT, OnClearRecent)
END_MESSAGE_MAP()

BOOL ConnectionPage::OnInitDialog() {
    // Fill the list before the base class selects an entry.
    auto* list = static_cast<CComboBox*>(GetDlgItem(IDC_ENCODING));
    for (const std::string& name : viewer::optionValues(*viewer::findOption("encoding"))) {
        list->AddString(toCString(name));
    }
    CPropertyPage::OnInitDialog();
    GetDlgItem(IDC_CLEAR_RECENT)->EnableWindow(!store_.recent().empty());
    return TRUE;
}

void ConnectionPage::DoDataExchange(CDataExchange* exchange) {
    CPropertyPage::DoDataExchange(exchange);
    exchangeCheck(exchange, IDC_VIEW_ONLY, options_.viewOnly);
    exchangeCheck(exchange, IDC_SHARED, options_.shared);
    exchangeCheck(exchange, IDC_CLIPBOARD, options_.clipboard);
    exchangeCheck(exchange, IDC_REQUIRE_256_BIT, options_.require256Bit);
    CString encoding = toCString(options_.encoding);
    DDX_CBStringExact(exchange, IDC_ENCODING, encoding);
    options_.encoding = fromCString(encoding);
}

void ConnectionPage::OnClearRecent() {
    try {
        store_.clearRecent();
    } catch (const std::exception& error) {
        AfxMessageBox(toCString(error.what()));
    }
    GetDlgItem(IDC_CLEAR_RECENT)->EnableWindow(FALSE);
}

bool showOptions(viewer::ViewerOptions& options, viewer::SettingsStore& store, CWnd* parent) {
    viewer::ViewerOptions changed = options;
    DisplayPage display(changed);
    ConnectionPage connection(changed, store);
    CPropertySheet sheet(_T("Options"), parent);
    sheet.m_psh.dwFlags |= PSH_NOAPPLYNOW;
    sheet.AddPage(&display);
    sheet.AddPage(&connection);
    if (sheet.DoModal() != IDOK) return false;
    options = changed;
    return true;
}

BEGIN_MESSAGE_MAP(LauncherDialog, CDialog)
    ON_BN_CLICKED(IDC_OPTIONS, OnOptions)
    ON_BN_CLICKED(IDC_OPEN_FILE, OnOpenFile)
    ON_BN_CLICKED(IDC_ABOUT, OnAbout)
END_MESSAGE_MAP()

BOOL LauncherDialog::OnInitDialog() {
    CDialog::OnInitDialog();
    const HICON icon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
    SetIcon(icon, TRUE);
    SetIcon(icon, FALSE);
    fillAddresses();
    std::string address = connection_.address;
    if (address.empty() && !store_.recent().empty()) address = store_.recent().front();
    SetDlgItemText(IDC_ADDRESS, toCString(address));
    GetDlgItem(IDC_ADDRESS)->SetFocus();
    return FALSE;  // The focus is already correct.
}

void LauncherDialog::fillAddresses() {
    auto* list = static_cast<CComboBox*>(GetDlgItem(IDC_ADDRESS));
    list->ResetContent();
    for (const std::string& address : store_.recent()) list->AddString(toCString(address));
}

void LauncherDialog::OnOK() {
    CString text;
    GetDlgItemText(IDC_ADDRESS, text);
    text.Trim();
    try {
        if (text.IsEmpty()) throw std::invalid_argument("Type the name or the address of a computer.");
        connection_.address = fromCString(text);
        parseEndpoint(connection_.address);
    } catch (const std::invalid_argument& error) {
        AfxMessageBox(toCString(error.what()));
        GetDlgItem(IDC_ADDRESS)->SetFocus();
        return;
    }
    CDialog::OnOK();
}

void LauncherDialog::OnOptions() {
    const std::string address = controlText(*this, IDC_ADDRESS);
    if (showOptions(connection_.options, store_, this)) {
        try {
            store_.setDefaults(connection_.options);
        } catch (const std::exception& error) {
            AfxMessageBox(toCString(error.what()));
        }
    }
    // The user can clear the list in the options window.
    fillAddresses();
    SetDlgItemText(IDC_ADDRESS, toCString(address));
}

void LauncherDialog::OnOpenFile() {
    CFileDialog dialog(TRUE, _T("solidvnc"), nullptr, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY,
                       _T("SolidVNC connections (*.solidvnc)|*.solidvnc||"), this);
    if (dialog.DoModal() != IDOK) return;
    try {
        const std::string path = fromCString(dialog.GetPathName());
        const auto text = viewer::readFile(path);
        if (!text) throw std::runtime_error("Cannot read the file " + path + ".");
        connection_ = viewer::parseConnection(*text, connection_.options);
        SetDlgItemText(IDC_ADDRESS, toCString(connection_.address));
    } catch (const std::exception& error) {
        AfxMessageBox(toCString(error.what()));
    }
}

void LauncherDialog::OnAbout() { AboutDialog(this).DoModal(); }

}  // namespace solidvnc::gui
