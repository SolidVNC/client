// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/dialogs.h"

#include <algorithm>
#include <initializer_list>
#include <string_view>
#include <tuple>
#include <utility>

#include "gui/computer_dialog.h"
#include "gui/text.h"
#include "solidvnc/base/endpoint.h"
#include "solidvnc/base/files.h"
#include "solidvnc/tls/random.h"
#include "viewer/gateway.h"
#include "viewer/server_address.h"

namespace solidvnc::gui {
namespace {

/** The height of the band with the logo, in dialog units. */
constexpr int kBandHeight = 26;

/** The timer that reads the position of the mouse for the random numbers, and its interval in milliseconds. */
constexpr UINT_PTR kMouseTimer = 1;
constexpr UINT kMouseInterval = 20;

/**
 * Save the gateway, and tell the user about a failure.
 * @param store    Keeps the gateway.
 * @param gateway  The gateway.
 */
void keepGateway(viewer::SettingsStore& store, const viewer::GatewaySettings& gateway) {
    try {
        store.setGateway(gateway);
    } catch (const std::exception& error) {
        AfxMessageBox(toCString(error.what()));
    }
}

/**
 * Disable the controls for the settings that the user cannot change, and tell who locked them.
 * @param page      The page. It has the text IDC_LOCKED, which is not visible.
 * @param locked    The settings that the user cannot change.
 * @param controls  The names of the settings and the numbers of their controls.
 */
void lockControls(CWnd& page, const viewer::LockedSettings& locked,
                  std::initializer_list<std::pair<std::string_view, int>> controls) {
    for (const auto& [name, control] : controls) {
        if (!locked.has(name)) continue;
        page.GetDlgItem(control)->EnableWindow(FALSE);
        page.GetDlgItem(IDC_LOCKED)->ShowWindow(SW_SHOW);
    }
}

}  // namespace

CString securityText(const SecurityInfo& security) {
    CString text;
    if (security.encryptionBits > 0) {
        text.Format(_T("The connection has %d-bit encryption."), security.encryptionBits);
        if (!security.identified) text += _T(" The server does not show who it is.");
    } else {
        text = _T("Other people on the network can see your keys and the screen.");
    }
    return text;
}

const TCHAR* securityTitle(const SecurityInfo& security) {
    return security.encryptionBits > 0 ? _T("Encrypted connection") : _T("This connection is not encrypted");
}

COLORREF securityColor(const SecurityInfo& security) {
    return security.encryptionBits > 0 ? palette().icon : palette().warning;
}

BOOL RandomDialog::OnInitDialog() {
    StyledDialog::OnInitDialog();
    setFont(fonts_.bold, {IDC_RANDOM_LABEL});
    icon_.attach(IDC_RANDOM_ICON, this, Icon::Lock);
    GetCursorPos(&outside_);
    SetTimer(kMouseTimer, kMouseInterval, nullptr);
    return TRUE;
}

BOOL RandomDialog::PreTranslateMessage(MSG* message) {
    const UINT type = message->message;
    if (type == WM_TIMER && message->wParam == kMouseTimer) {
        addOutsidePosition();
        return TRUE;
    }
    const bool key = type >= WM_KEYFIRST && type <= WM_KEYLAST;
    if (!key && type != WM_MOUSEMOVE) return StyledDialog::PreTranslateMessage(message);
    if (type == WM_KEYDOWN && message->wParam == VK_ESCAPE) {
        EndDialog(IDCANCEL);
        return TRUE;
    }
    // A character always comes together with its key, thus it is not a new event.
    if (type != WM_CHAR && type != WM_SYSCHAR) add(static_cast<std::uint32_t>(message->wParam ^ message->lParam));
    return TRUE;
}

void RandomDialog::addOutsidePosition() {
    CPoint position;
    CRect dialog;
    GetCursorPos(&position);
    GetWindowRect(&dialog);
    if (position == outside_ || dialog.PtInRect(position)) return;
    outside_ = position;
    add(static_cast<std::uint32_t>(MAKELONG(position.x, position.y)));
}

void RandomDialog::add(std::uint32_t value) {
    const double part = tls::addRandomEvent(value);
    SendDlgItemMessage(IDC_RANDOM_PROGRESS, PBM_SETPOS, static_cast<WPARAM>(part * 100));
    if (tls::randomReady()) EndDialog(IDOK);
}

BOOL IdentityDialog::OnInitDialog() {
    StyledDialog::OnInitDialog();
    const bool isNew = question_ == viewer::TrustQuestion::New;
    setFont(fonts_.bold, {IDC_IDENTITY_LABEL, IDC_IDENTITY_COMPUTER_LABEL, IDC_CATCHPHRASE_LABEL,
                          IDC_FINGERPRINT_LABEL});
    icon_.attach(IDC_IDENTITY_ICON, this, isNew ? Icon::Eye : Icon::Warning,
                 isNew ? palette().icon : palette().warning);
    SetDlgItemText(IDC_IDENTITY_TEXT, toCString(viewer::trustText(question_, gateway_)));
    if (gateway_) {
        SetWindowText(_T("Is this the correct gateway?"));
        SetDlgItemText(IDC_IDENTITY_COMPUTER_LABEL, _T("Gateway"));
    }
    SetDlgItemText(IDC_IDENTITY_COMPUTER, toCString(computer_));
    removeMargins({IDC_CATCHPHRASE, IDC_FINGERPRINT});
    const bool missing = question_ == viewer::TrustQuestion::Missing;
    SetDlgItemText(IDC_CATCHPHRASE, toCString(missing ? "None" : identity_.catchphrase));
    SetDlgItemText(IDC_FINGERPRINT, toCString(missing ? "None" : identity_.fingerprint));
    return TRUE;
}

BOOL InformationDialog::OnInitDialog() {
    StyledDialog::OnInitDialog();
    setFont(fonts_.heading, {IDC_CONNECT_HEADING, IDC_SECURITY_HEADING});
    setFont(fonts_.bold, {IDC_COMPUTER_LABEL, IDC_SECURITY_LABEL, IDC_CATCHPHRASE_LABEL});
    const SecurityInfo& security = information_.security;
    divider_.SubclassDlgItem(IDC_DIVIDER, this);
    icons_[0].attach(IDC_COMPUTER_ICON, this, Icon::Computer);
    icons_[1].attach(IDC_SECURITY_ICON, this, security.encryptionBits > 0 ? Icon::Lock : Icon::Warning,
                     securityColor(security));
    icons_[2].attach(IDC_IDENTITY_ICON, this, Icon::Eye);

    SetDlgItemText(IDC_COMPUTER_LABEL, toCString(information_.name));
    CString text;
    text.Format(_T("Address: %s\nScreen: %d x %d"), static_cast<LPCTSTR>(toCString(information_.address)),
                information_.screen.width, information_.screen.height);
    if (information_.path) text += toCString(std::string("\nPath: ") + viewer::pathText(*information_.path));
    SetDlgItemText(IDC_COMPUTER_TEXT, text);
    text = _T("None");
    if (security.encryptionBits > 0) {
        text.Format(_T("%d bits\n%s"), security.encryptionBits, static_cast<LPCTSTR>(toCString(security.name)));
    }
    SetDlgItemText(IDC_SECURITY, text);
    removeMargins({IDC_CATCHPHRASE});
    const std::string& phrase = information_.identity.catchphrase;
    SetDlgItemText(IDC_CATCHPHRASE, toCString(phrase.empty() ? "The server does not show who it is." : phrase));
    return TRUE;
}

BOOL AboutDialog::OnInitDialog() {
    StyledDialog::OnInitDialog();
    showBand(kBandHeight);
    setFont(fonts_.bold, {IDC_VERSION_TEXT});
    SetDlgItemText(IDC_VERSION_TEXT, toCString("SolidVNC " SOLIDVNC_VERSION));
    return TRUE;
}

void OptionsPage::exchangeCheck(CDataExchange* exchange, int control, bool& value) {
    int checked = value ? BST_CHECKED : BST_UNCHECKED;
    DDX_Check(exchange, control, checked);
    value = checked == BST_CHECKED;
}

BOOL DisplayPage::OnInitDialog() {
    CPropertyPage::OnInitDialog();
    lockControls(*this, locked_, {{"scaling", IDC_SCALE_FIT}, {"scaling", IDC_SCALE_ACTUAL},
                                  {"scaling", IDC_SCALE_RESIZE}, {"full-screen", IDC_FULL_SCREEN}});
    return TRUE;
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
    GetDlgItem(IDC_CLEAR_RECENT)->ShowWindow(store_ != nullptr ? SW_SHOW : SW_HIDE);
    GetDlgItem(IDC_CLEAR_RECENT)->EnableWindow(store_ != nullptr && !store_->recent().empty());
    // This setting is for all computers, thus the page for one computer does not have it.
    GetDlgItem(IDC_OPEN_LINKS)->ShowWindow(store_ != nullptr && systemLinks_ ? SW_SHOW : SW_HIDE);
    lockControls(*this, locked_, {{"view-only", IDC_VIEW_ONLY}, {"shared", IDC_SHARED}, {"clipboard", IDC_CLIPBOARD},
                                  {"sound", IDC_SOUND}, {"video", IDC_VIDEO}, {"chat", IDC_CHAT},
                                  {"files", IDC_FILES}, {"printing", IDC_PRINTING},
                                  {"single-sign-on", IDC_SINGLE_SIGN_ON}, {"require-256-bit", IDC_REQUIRE_256_BIT},
                                  {"preview", IDC_PREVIEW}, {"encoding", IDC_ENCODING}});
    return TRUE;
}

void ConnectionPage::applyLinks() const {
    if (!systemLinks_ || links_ == *systemLinks_ || setOpensLinks(links_)) return;
    AfxMessageBox(_T("macOS did not change the program for links. Put SolidVNC Quick Launcher in Applications, ")
                  _T("and try again."));
}

void ConnectionPage::DoDataExchange(CDataExchange* exchange) {
    CPropertyPage::DoDataExchange(exchange);
    exchangeCheck(exchange, IDC_VIEW_ONLY, options_.viewOnly);
    exchangeCheck(exchange, IDC_SHARED, options_.shared);
    exchangeCheck(exchange, IDC_CLIPBOARD, options_.clipboard);
    exchangeCheck(exchange, IDC_SOUND, options_.sound);
    exchangeCheck(exchange, IDC_VIDEO, options_.video);
    exchangeCheck(exchange, IDC_CHAT, options_.chat);
    exchangeCheck(exchange, IDC_FILES, options_.files);
    exchangeCheck(exchange, IDC_PRINTING, options_.printing);
    exchangeCheck(exchange, IDC_SINGLE_SIGN_ON, options_.singleSignOn);
    exchangeCheck(exchange, IDC_REQUIRE_256_BIT, options_.require256Bit);
    exchangeCheck(exchange, IDC_PREVIEW, options_.preview);
    exchangeCheck(exchange, IDC_OPEN_LINKS, links_);
    CString encoding = toCString(options_.encoding);
    DDX_CBStringExact(exchange, IDC_ENCODING, encoding);
    options_.encoding = fromCString(encoding);
}

void ConnectionPage::OnClearRecent() {
    try {
        store_->clearRecent();
    } catch (const std::exception& error) {
        AfxMessageBox(toCString(error.what()));
    }
    GetDlgItem(IDC_CLEAR_RECENT)->EnableWindow(FALSE);
}

BOOL GatewayPage::OnInitDialog() {
    CPropertyPage::OnInitDialog();
    lockControls(*this, locked_, {{viewer::LockedSettings::kGateway, IDC_GATEWAY_ADDRESS}});
    return TRUE;
}

void GatewayPage::DoDataExchange(CDataExchange* exchange) {
    CPropertyPage::DoDataExchange(exchange);
    CString address = toCString(settings_.address);
    DDX_Text(exchange, IDC_GATEWAY_ADDRESS, address);
    if (exchange->m_bSaveAndValidate && !address.Trim().IsEmpty()) {
        try {
            viewer::parseGatewayAddress(fromCString(address));
        } catch (const std::invalid_argument& error) {
            AfxMessageBox(toCString(error.what()));
            exchange->Fail();
        }
    }
    CString key = toCString(settings_.accessKey);
    DDX_Text(exchange, IDC_GATEWAY_KEY, key);
    settings_ = {fromCString(address), fromCString(key.Trim())};
}

bool needGateway(viewer::SettingsStore& store, CWnd* parent) {
    viewer::GatewaySettings gateway = store.gateway();
    if (!gateway.address.empty()) return true;
    GatewayPage page(gateway, store.locked());
    CPropertySheet sheet(_T("This code needs a gateway"), parent);
    sheet.m_psh.dwFlags |= PSH_NOAPPLYNOW;
    sheet.AddPage(&page);
    if (sheet.DoModal() != IDOK) return false;
    keepGateway(store, gateway);
    return !store.gateway().address.empty();
}

bool showOptions(viewer::ViewerOptions& options, viewer::SettingsStore& store, CWnd* parent) {
    viewer::ViewerOptions changed = options;
    store.locked().apply(changed);
    DisplayPage display(changed, store.locked());
    ConnectionPage connection(changed, store.locked(), &store);
    viewer::GatewaySettings gateway = store.gateway();
    GatewayPage gatewayPage(gateway, store.locked());
    CPropertySheet sheet(_T("Options"), parent);
    sheet.m_psh.dwFlags |= PSH_NOAPPLYNOW;
    sheet.AddPage(&display);
    sheet.AddPage(&connection);
    sheet.AddPage(&gatewayPage);
    if (sheet.DoModal() != IDOK) return false;
    options = changed;
    connection.applyLinks();
    keepGateway(store, gateway);
    return true;
}

LauncherDialog::LauncherDialog(viewer::SettingsStore& store, viewer::ComputerList& computers,
                               viewer::SavedConnection initial)
    : StyledDialog(IDD_LAUNCHER, nullptr), store_(store), computers_(computers), connection_(std::move(initial)),
      defaults_(computers_.find(connection_.name) == nullptr ? connection_.options : store_.defaults()) {}

BEGIN_MESSAGE_MAP(LauncherDialog, StyledDialog)
    ON_BN_CLICKED(IDC_OPTIONS, OnOptions)
    ON_BN_CLICKED(IDC_SAVE, OnSave)
    ON_BN_CLICKED(IDC_OPEN_FILE, OnOpenFile)
    ON_BN_CLICKED(IDC_ABOUT, OnAbout)
    ON_CONTROL_RANGE(BN_CLICKED, IDC_RECENT_FIRST, IDC_RECENT_LAST, OnRecent)
END_MESSAGE_MAP()

BOOL LauncherDialog::OnInitDialog() {
    StyledDialog::OnInitDialog();
    const HICON icon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
    SetIcon(icon, TRUE);
    SetIcon(icon, FALSE);

    showBand(kBandHeight);
    setFont(fonts_.heading, {IDC_CONNECT_HEADING, IDC_RECENT_HEADING});
    setFont(fonts_.bold, {IDC_COMPUTER_LABEL});
    setFont(fonts_.link, {IDC_OPEN_FILE});
    icons_[0].attach(IDC_COMPUTER_ICON, this, Icon::Computer);
    icons_[1].attach(IDC_RECENT_ICON, this, Icon::Clock);
    divider_.SubclassDlgItem(IDC_DIVIDER, this);
    openFile_.SubclassDlgItem(IDC_OPEN_FILE, this);
    openFile_.fitToText();
    tips_.Create(this);
    for (auto& [button, control, picture] :
         {std::tuple{&options_, IDC_OPTIONS, Icon::Options}, std::tuple{&about_, IDC_ABOUT, Icon::Info}}) {
        button->SubclassDlgItem(control, this);
        button->setIcon(picture, palette().bandText);
        button->setBackground(palette().band);
        CString name;
        button->GetWindowText(name);
        name.Remove(_T('&'));
        tips_.AddTool(button, name);
    }
    for (std::size_t i = 0; i < recent_.size(); ++i) {
        recent_[i].SubclassDlgItem(IDC_RECENT_FIRST + static_cast<int>(i), this);
        recent_[i].SetFont(&fonts_.link);
        recent_[i].GetWindowRect(recentAreas_[i]);
        ScreenToClient(recentAreas_[i]);
    }
    SetDlgItemText(IDC_ADDRESS_EXAMPLES, toCString(viewer::addressExamples()));
    fillAddresses();
    std::string address = computers_.find(connection_.name) == nullptr ? connection_.address : connection_.name;
    if (address.empty() && !store_.recent().empty()) address = store_.recent().front();
    SetDlgItemText(IDC_ADDRESS, toCString(address));
    GetDlgItem(IDC_ADDRESS)->SetFocus();
    return FALSE;  // The focus is already correct.
}

void LauncherDialog::fillAddresses() {
    auto* list = static_cast<CComboBox*>(GetDlgItem(IDC_ADDRESS));
    list->ResetContent();
    const std::vector<std::string>& last = store_.recent();
    for (const std::string& address : last) list->AddString(toCString(address));
    for (const viewer::SavedConnection* computer : computers_.search("")) {
        const bool shown = std::find(last.begin(), last.end(), computer->name) != last.end();
        if (!shown) list->AddString(toCString(computer->name));
    }

    for (std::size_t i = 0; i < recent_.size(); ++i) {
        const bool used = i < last.size();
        recent_[i].ShowWindow(used ? SW_SHOW : SW_HIDE);
        if (!used) continue;
        recent_[i].MoveWindow(recentAreas_[i]);
        recent_[i].SetWindowText(toCString(last[i]));
        recent_[i].fitToText();
    }
    GetDlgItem(IDC_RECENT_EMPTY)->ShowWindow(last.empty() ? SW_SHOW : SW_HIDE);
}

void LauncherDialog::OnRecent(UINT control) {
    SetDlgItemText(IDC_ADDRESS, toCString(store_.recent().at(control - IDC_RECENT_FIRST)));
    OnOK();
}

BOOL LauncherDialog::PreTranslateMessage(MSG* message) {
    if (tips_.m_hWnd != nullptr) tips_.RelayEvent(message);
    return StyledDialog::PreTranslateMessage(message);
}

void LauncherDialog::OnOK() {
    CString text;
    GetDlgItemText(IDC_ADDRESS, text);
    text.Trim();
    try {
        if (text.IsEmpty()) throw std::invalid_argument("Type the name or the address of a computer.");
        connection_ = computerFor(fromCString(text));
        connection_.recording = connection_.name.empty() && viewer::isRecording(connection_.address);
        if (!connection_.recording) viewer::parseServerAddress(connection_.address);
    } catch (const std::invalid_argument& error) {
        AfxMessageBox(toCString(error.what()));
        GetDlgItem(IDC_ADDRESS)->SetFocus();
        return;
    }
    CDialog::OnOK();
}

viewer::SavedConnection LauncherDialog::computerFor(const std::string& text) const {
    const viewer::SavedConnection* saved = computers_.find(text);
    return saved == nullptr ? viewer::SavedConnection{text, defaults_} : *saved;
}

void LauncherDialog::OnSave() {
    CString text;
    GetDlgItemText(IDC_ADDRESS, text);
    text.Trim();
    viewer::SavedConnection computer = computerFor(fromCString(text));
    if (!editComputer(computer, computers_, store_.locked(), this)) return;
    fillAddresses();
    SetDlgItemText(IDC_ADDRESS, toCString(computer.name));
}

void LauncherDialog::OnOptions() {
    const std::string address = controlText(*this, IDC_ADDRESS);
    if (showOptions(defaults_, store_, this)) {
        try {
            store_.setDefaults(defaults_);
        } catch (const std::exception& error) {
            AfxMessageBox(toCString(error.what()));
        }
    }
    // The user can clear the list in the options window.
    fillAddresses();
    SetDlgItemText(IDC_ADDRESS, toCString(address));
}

void LauncherDialog::OnOpenFile() {
    CString extensions;  // For example "*.solidvnc"
    for (const std::string_view extension : viewer::kConnectionExtensions) {
        if (!extensions.IsEmpty()) extensions += _T(';');
        extensions += _T('*') + toCString(std::string(extension));
    }
    CFileDialog dialog(TRUE, _T("solidvnc"), nullptr, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY,
                       _T("SolidVNC connections (") + extensions + _T(")|") + extensions +
                           _T("|SolidVNC recordings (*.svr)|*.svr||"), this);
    if (dialog.DoModal() != IDOK) return;
    const std::string path = fromCString(dialog.GetPathName());
    if (viewer::isRecording(path)) {
        connection_ = {.address = path, .options = defaults_, .recording = true};
        CDialog::OnOK();
        return;
    }
    try {
        const viewer::SavedConnection file =
            viewer::openConnectionFile(path, defaults_);
        defaults_ = file.options;
        SetDlgItemText(IDC_ADDRESS, toCString(file.address));
    } catch (const std::exception& error) {
        AfxMessageBox(toCString(error.what()));
    }
}

void LauncherDialog::OnAbout() { AboutDialog(this).DoModal(); }

}  // namespace solidvnc::gui
