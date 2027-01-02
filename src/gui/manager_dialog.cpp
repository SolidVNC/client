// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/manager_dialog.h"

#include <algorithm>
#include <stdexcept>

#include "gui/bitmap.h"
#include "gui/computer_dialog.h"
#include "gui/dialogs.h"
#include "gui/process.h"
#include "gui/text.h"
#include "gui/viewer_app.h"
#include "solidvnc/base/endpoint.h"
#include "solidvnc/base/files.h"
#include "viewer/server_address.h"
#include "viewer/text_lines.h"

namespace solidvnc::gui {
namespace {

/** The window gets this message after the user worked in a different window. */
constexpr UINT kReturnedMessage = WM_APP + 3;

// The sizes on a screen with 96 dots per inch.
constexpr int kMargin = 8;
constexpr int kHeaderHeight = 44;
constexpr int kControlHeight = 23;
constexpr int kButtonWidth = 80;
constexpr int kGroupWidth = 180;
constexpr int kGroupHeight = 30;
constexpr int kDivider = 2;

/** The file that keeps the last view, and its contents for the table. */
constexpr std::string_view kViewFile = "manager.txt";
constexpr std::string_view kDetails = "view = details\n";

/** The first picture in the image list is for a computer without a picture. */
constexpr int kNoPicture = 0;

/**
 * Get the text for the number of computers.
 * @param count  The number.
 */
std::string countText(std::size_t count) {
    return std::to_string(count) + (count == 1 ? " computer" : " computers");
}

/**
 * Get the command line for the viewer window.
 * @param computer  The name of a saved computer, or an address.
 * @param wake      True to start the computer over the network first.
 */
std::vector<std::string> viewerArguments(const std::string& computer, bool wake) {
    return wake ? std::vector<std::string>{"--wake", computer} : std::vector<std::string>{computer};
}

}  // namespace

void GroupList::DrawItem(DRAWITEMSTRUCT* item) {
    if (item->itemID == static_cast<UINT>(-1)) return;
    CDC& dc = *CDC::FromHandle(item->hDC);
    const CRect area(item->rcItem);
    const bool selected = (item->itemState & ODS_SELECTED) != 0;
    const COLORREF background = GetSysColor(selected ? COLOR_BTNFACE : COLOR_WINDOW);
    dc.FillSolidRect(area, background);
    CString text;
    GetText(static_cast<int>(item->itemID), text);
    dc.SetTextColor(GetSysColor(selected ? COLOR_BTNTEXT : COLOR_WINDOWTEXT));
    // The first line is for all computers. The others are groups.
    CRect place(area);
    place.right = place.left + area.Height() * 3 / 2;
    place.DeflateRect(0, area.Height() / 5);
    drawIcon(dc, place, item->itemID == 0 ? Icon::Grid : Icon::Group, palette().icon, background);
    place = area;
    place.left += area.Height() * 3 / 2;
    dc.DrawText(text, place, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    if ((item->itemState & ODS_FOCUS) != 0) dc.DrawFocusRect(area);
}

BEGIN_MESSAGE_MAP(SearchBox, CEdit)
    ON_WM_PAINT()
END_MESSAGE_MAP()

void SearchBox::OnPaint() {
    Default();
    if (GetWindowTextLength() != 0) return;
    // The function of Windows for this needs Windows XP.
    CClientDC dc(this);
    CRect area;
    GetClientRect(area);
    area.left += area.Height() / 4;
    CFont* const old = dc.SelectObject(GetFont());
    dc.SetBkMode(TRANSPARENT);
    dc.SetTextColor(GetSysColor(COLOR_GRAYTEXT));
    dc.DrawText(_T("Type an address, or search"), area, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    dc.SelectObject(old);
}

BEGIN_MESSAGE_MAP(ManagerDialog, StyledDialog)
    ON_WM_PAINT()
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_WM_ACTIVATE()
    ON_WM_INITMENUPOPUP()
    ON_WM_CONTEXTMENU()
    ON_MESSAGE(kReturnedMessage, OnReturned)
    ON_EN_CHANGE(IDC_SEARCH, OnSearchChanged)
    ON_LBN_SELCHANGE(IDC_GROUPS, OnGroupChanged)
    ON_NOTIFY(LVN_ITEMCHANGED, IDC_COMPUTERS, OnSelectionChanged)
    ON_NOTIFY(LVN_GETDISPINFO, IDC_COMPUTERS, OnImageWanted)
    ON_NOTIFY(LVN_KEYDOWN, IDC_COMPUTERS, OnListKey)
    ON_NOTIFY(NM_DBLCLK, IDC_COMPUTERS, OnListDoubleClick)
    ON_COMMAND(ID_MANAGER_CONNECT, OnConnect)
    ON_COMMAND(ID_MANAGER_WAKE, OnWake)
    ON_COMMAND(ID_MANAGER_NEW, OnNew)
    ON_COMMAND(ID_MANAGER_EDIT, OnEdit)
    ON_COMMAND(ID_MANAGER_DELETE, OnDelete)
    ON_COMMAND(ID_MANAGER_SEARCH, OnSearch)
    ON_COMMAND(ID_MANAGER_PICTURES, OnPictures)
    ON_COMMAND(ID_MANAGER_DETAILS, OnDetails)
    ON_COMMAND(IDC_ABOUT, OnAbout)
END_MESSAGE_MAP()

ManagerDialog::ManagerDialog(const viewer::SettingsStore& store, viewer::ComputerList& computers)
    : StyledDialog(IDD_MANAGER, nullptr), store_(store), computers_(computers), thumbnails_(viewer::thumbnailDirectory()) {}

void ManagerDialog::DoDataExchange(CDataExchange* exchange) {
    StyledDialog::DoDataExchange(exchange);
    DDX_Control(exchange, IDC_GROUPS, groupList_);
    DDX_Control(exchange, IDC_SEARCH, search_);
    DDX_Control(exchange, IDC_COMPUTERS, list_);
}

BOOL ManagerDialog::OnInitDialog() {
    StyledDialog::OnInitDialog();
    band_.height = scaled(kHeaderHeight);
    menu_.LoadMenu(IDR_MANAGER);
    SetMenu(&menu_);
    const HICON icon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
    SetIcon(icon, TRUE);
    SetIcon(icon, FALSE);
    keys_ = ::LoadAccelerators(AfxGetResourceHandle(), MAKEINTRESOURCE(IDR_MANAGER));
    status_.Create(WS_CHILD | WS_VISIBLE | CCS_NOPARENTALIGN | CCS_NORESIZE | SBARS_SIZEGRIP, CRect(), this, IDC_STATUS);
    groupList_.SetItemHeight(0, scaled(kGroupHeight));

    const Size size = pictureSize();
    images_.Create(size.width, size.height, ILC_COLOR24, 1, 16);
    addEmptyPicture();
    list_.SetImageList(&images_, LVSIL_NORMAL);
    list_.SendMessage(LVM_SETICONSPACING, 0, MAKELPARAM(size.width + scaled(24), size.height + scaled(48)));
    list_.SetExtendedStyle(LVS_EX_FULLROWSELECT);
    list_.InsertColumn(0, _T("Name"), LVCFMT_LEFT, scaled(180));
    list_.InsertColumn(1, _T("Address"), LVCFMT_LEFT, scaled(180));
    list_.InsertColumn(2, _T("Group"), LVCFMT_LEFT, scaled(120));

    CRect screen(0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    SystemParametersInfo(SPI_GETWORKAREA, 0, &screen, 0);
    SetWindowPos(nullptr, 0, 0, std::min(scaled(780), screen.Width()), std::min(scaled(540), screen.Height()),
                 SWP_NOMOVE | SWP_NOZORDER);
    CenterWindow();
    layOut();
    setDetails(readFile(joinPath(settingsDirectory(), kViewFile)) == kDetails);
    fillGroups();
    fillComputers("");
    search_.SetFocus();
    return FALSE;  // The focus is already correct.
}

int ManagerDialog::scaled(int size) const {
    const CClientDC dc(const_cast<ManagerDialog*>(this));
    return MulDiv(size, dc.GetDeviceCaps(LOGPIXELSX), 96);
}

void ManagerDialog::layOut() {
    if (list_.m_hWnd == nullptr || status_.m_hWnd == nullptr) return;
    CRect client;
    GetClientRect(client);
    const int margin = scaled(kMargin);
    const int height = scaled(kControlHeight);
    const int header = band_.height;
    const int buttonLeft = client.right - margin - scaled(kButtonWidth);
    const int searchLeft = bandLogoWidth(header);
    const int line = (header - height) / 2;
    search_.MoveWindow(searchLeft, line, std::max(0, buttonLeft - margin - searchLeft), height);
    GetDlgItem(ID_MANAGER_NEW)->MoveWindow(buttonLeft, line, scaled(kButtonWidth), height);

    const int top = header + 1;  // One line is below the header.
    const int bottom = std::max<int>(top, client.bottom - height);
    status_.MoveWindow(0, bottom, client.Width(), height);
    const int groups = scaled(kGroupWidth);
    const int listLeft = groups + scaled(kDivider);
    const int width = std::max<int>(0, client.right - listLeft);
    groupList_.MoveWindow(0, top, groups, bottom - top);
    const int space = scaled(kMargin);  // Between the line and the first picture
    list_.MoveWindow(listLeft, top + space, width, std::max(0, bottom - top - space));
    GetDlgItem(IDC_EMPTY)->MoveWindow(listLeft + margin, top + scaled(60), std::max(0, width - 2 * margin), scaled(60));
    list_.Arrange(LVA_DEFAULT);
    Invalidate();
}

void ManagerDialog::OnSize(UINT type, int width, int height) {
    StyledDialog::OnSize(type, width, height);
    if (status_.m_hWnd == nullptr) return;
    if (type == SIZE_MINIMIZED) return;
    // The part at the right side starts where the list starts.
    int parts[] = {scaled(kGroupWidth), -1};
    status_.SetParts(2, parts);
    layOut();
}

void ManagerDialog::OnGetMinMaxInfo(MINMAXINFO* info) {
    info->ptMinTrackSize = CPoint(scaled(480), scaled(280));
}

void ManagerDialog::OnPaint() {
    CPaintDC dc(this);
    CRect client;
    GetClientRect(client);
    const int header = band_.height;
    const COLORREF divider = palette().divider;
    dc.FillSolidRect(0, header, client.Width(), 1, divider);
    dc.FillSolidRect(scaled(kGroupWidth), header + 1, scaled(kDivider), client.Height(), divider);
}

BOOL ManagerDialog::PreTranslateMessage(MSG* message) {
    if (keys_ != nullptr && ::TranslateAccelerator(m_hWnd, keys_, message)) return TRUE;
    // Without this, the Escape key closes the window.
    if (message->message == WM_KEYDOWN && message->wParam == VK_ESCAPE) {
        search_.SetWindowText(_T(""));
        return TRUE;
    }
    return StyledDialog::PreTranslateMessage(message);
}

void ManagerDialog::OnActivate(UINT state, CWnd* other, BOOL minimized) {
    StyledDialog::OnActivate(state, other, minimized);
    // A message box is not possible here, thus do the work later.
    if (state != WA_INACTIVE) PostMessage(kReturnedMessage);
}

LRESULT ManagerDialog::OnReturned(WPARAM, LPARAM) {
    if (groups_.empty()) return 0;  // The window is not complete.
    // A viewer that ended has a new picture.
    for (const std::string& address : opened_) {
        const auto known = pictures_.find(address);
        if (known == pictures_.end()) continue;
        const auto picture = thumbnails_.load(address);
        if (picture) known->second = setPicture(known->second == kNoPicture ? -1 : known->second, *picture);
    }
    if (!opened_.empty()) list_.Invalidate();
    // The quick launcher can change the list.
    if (reloadComputers(computers_)) {
        const viewer::SavedConnection* computer = selected();
        const std::string name = computer == nullptr ? "" : computer->name;
        fillGroups();
        fillComputers(name);
    }
    return 0;
}

void ManagerDialog::fillGroups() {
    const int line = groupList_.GetCurSel();
    const std::optional<std::string> old = line < 0 ? std::nullopt : groups_[static_cast<std::size_t>(line)];
    groups_ = {std::nullopt};
    for (std::string& group : computers_.groups()) groups_.emplace_back(std::move(group));
    const std::string none;
    if (groups_.size() > 1 && !computers_.search("", &none).empty()) groups_.emplace_back(none);

    groupList_.ResetContent();
    for (const auto& group : groups_) {
        groupList_.AddString(!group ? CString(_T("All computers")) : group->empty() ? CString(_T("No group")) : toCString(*group));
    }
    const auto found = std::find(groups_.begin(), groups_.end(), old);
    groupList_.SetCurSel(found == groups_.end() ? 0 : static_cast<int>(found - groups_.begin()));
}

void ManagerDialog::fillComputers(const std::string& selected) {
    const std::string text = searchText();
    const auto& group = groups_[static_cast<std::size_t>(std::max(0, groupList_.GetCurSel()))];
    const auto found = computers_.search(text, group ? &*group : nullptr);

    filling_ = true;
    list_.SetRedraw(FALSE);
    list_.DeleteAllItems();
    names_.clear();
    int select = 0;
    for (const viewer::SavedConnection* computer : found) {
        const int item = static_cast<int>(names_.size());
        // The list asks for the picture when the item is visible.
        list_.InsertItem(item, toCString(computer->name), I_IMAGECALLBACK);
        list_.SetItemText(item, 1, toCString(computer->address));
        list_.SetItemText(item, 2, toCString(computer->group));
        if (computer->name == selected) select = item;
        names_.push_back(computer->name);
    }
    if (!names_.empty()) {
        constexpr UINT kState = LVIS_SELECTED | LVIS_FOCUSED;
        list_.SetItemState(select, kState, kState);
        list_.EnsureVisible(select, FALSE);
    }
    list_.SetRedraw(TRUE);
    list_.Invalidate();
    filling_ = false;

    CWnd& message = *GetDlgItem(IDC_EMPTY);
    if (names_.empty()) {
        message.SetWindowText(computers_.size() == 0
                                  ? CString(_T("There are no saved computers. Push New to add one, or type an ")
                                            _T("address above and push the Enter key."))
                                  : toCString("No saved computer has the text \"" + text +
                                              "\". Push the Enter key to connect to this address."));
    }
    // The message is below the list.
    if (names_.empty() && GetFocus() == &list_) search_.SetFocus();
    message.ShowWindow(names_.empty() ? SW_SHOW : SW_HIDE);
    list_.ShowWindow(names_.empty() ? SW_HIDE : SW_SHOW);
    updateStatus();
}

void ManagerDialog::updateStatus() {
    status_.SetText(toCString(countText(names_.size())), 0, 0);
    const viewer::SavedConnection* computer = selected();
    status_.SetText(computer == nullptr ? CString() : toCString(computer->address), 1, 0);
}

const viewer::SavedConnection* ManagerDialog::selected() const {
    const int item = list_.GetNextItem(-1, LVNI_SELECTED);
    return item < 0 ? nullptr : computers_.find(names_[static_cast<std::size_t>(item)]);
}

void ManagerDialog::addEmptyPicture() {
    const Size size = pictureSize();
    CClientDC screen(this);
    CDC dc;
    dc.CreateCompatibleDC(&screen);
    CBitmap bitmap;
    bitmap.CreateCompatibleBitmap(&screen, size.width, size.height);
    CBitmap* const old = dc.SelectObject(&bitmap);
    CRect area(0, 0, size.width, size.height);
    constexpr COLORREF kGray = RGB(0xEC, 0xEE, 0xF2);
    dc.FillSolidRect(area, kGray);
    area.DeflateRect(0, size.height / 5);
    drawIcon(dc, area, Icon::Computer, palette().icon, kGray);
    dc.SelectObject(old);
    ImageList_Add(images_, bitmap, nullptr);
}

int ManagerDialog::pictureNumber(const viewer::SavedConnection& computer) {
    viewer::ViewerOptions options = computer.options;
    store_.locked().apply(options);
    if (!options.preview) return kNoPicture;
    const auto [entry, isNew] = pictures_.try_emplace(computer.address, kNoPicture);
    if (isNew) {
        if (const auto picture = thumbnails_.load(computer.address)) entry->second = setPicture(-1, *picture);
    }
    return entry->second;
}

int ManagerDialog::setPicture(int number, const Framebuffer& picture) {
    const Size size = pictureSize();
    const Framebuffer fitted = viewer::fitPicture(picture, size);
    CClientDC dc(this);
    CBitmap bitmap;
    bitmap.Attach(BitmapFormat(size).make(dc, fitted.row(0)));
    if (number < 0) return std::max(kNoPicture, ImageList_Add(images_, bitmap, nullptr));
    ImageList_Replace(images_, number, bitmap, nullptr);
    return number;
}

void ManagerDialog::OnImageWanted(NMHDR* header, LRESULT* result) {
    LVITEM& item = reinterpret_cast<NMLVDISPINFO*>(header)->item;
    if ((item.mask & LVIF_IMAGE) != 0) {
        const viewer::SavedConnection* computer = computers_.find(names_[static_cast<std::size_t>(item.iItem)]);
        item.iImage = computer == nullptr ? kNoPicture : pictureNumber(*computer);
    }
    *result = 0;
}

void ManagerDialog::OnSelectionChanged(NMHDR*, LRESULT* result) {
    if (!filling_) updateStatus();
    *result = 0;
}

void ManagerDialog::OnListKey(NMHDR* header, LRESULT* result) {
    if (reinterpret_cast<NMLVKEYDOWN*>(header)->wVKey == VK_DELETE) OnDelete();
    *result = 0;
}

void ManagerDialog::OnListDoubleClick(NMHDR*, LRESULT* result) {
    OnConnect();
    *result = 0;
}

std::string ManagerDialog::searchText() const {
    const std::string text = controlText(*this, IDC_SEARCH);
    return std::string(viewer::trim(text));
}

void ManagerDialog::OnSearchChanged() {
    if (filling_ || groups_.empty()) return;
    groupList_.SetCurSel(0);  // A search examines all computers.
    fillComputers("");
}

void ManagerDialog::OnGroupChanged() {
    clearSearch();
    fillComputers("");
}

void ManagerDialog::clearSearch() {
    filling_ = true;
    search_.SetWindowText(_T(""));
    filling_ = false;
}

void ManagerDialog::OnOK() {
    const std::string text = searchText();
    if (GetFocus() != &search_ || text.empty()) {
        OnConnect();
        return;
    }
    if (const viewer::SavedConnection* computer = computers_.guess(text)) {
        connect(computer->name);
        return;
    }
    try {
        viewer::parseServerAddress(text);
        if (text.front() == '-') throw std::invalid_argument("An address cannot start with a hyphen.");
        connect(text);
    } catch (const std::invalid_argument& error) {
        AfxMessageBox(toCString(error.what()));
    }
}

void ManagerDialog::OnConnect() {
    if (const viewer::SavedConnection* computer = selected()) connect(computer->name);
}

void ManagerDialog::OnWake() {
    if (const viewer::SavedConnection* computer = selected()) connect(computer->name, true);
}

#ifdef SOLIDVNC_SIMPLE_SYSTEM
void ManagerDialog::connect(const std::string& computer, bool wake) {
    // DOS runs only one program, and a program for the classic Mac OS can start
    // only one time. Thus the viewer uses this one.
    ShowWindow(SW_HIDE);
    static_cast<ViewerApp*>(AfxGetApp())->connectTo(viewerArguments(computer, wake));
    ShowWindow(SW_SHOW);
    // The pointer keeps the shape of the remote computer until it moves.
    SetCursor(AfxGetApp()->LoadStandardCursor(IDC_ARROW));
    rememberOpened(computer);
    PostMessage(kReturnedMessage);
}
#else
void ManagerDialog::connect(const std::string& computer, bool wake) {
    if (!startProgram(viewerArguments(computer, wake))) {
        AfxMessageBox(_T("The program cannot open the viewer window."));
        return;
    }
    rememberOpened(computer);
}
#endif

void ManagerDialog::rememberOpened(const std::string& computer) {
    const viewer::SavedConnection* saved = computers_.find(computer);
    if (saved != nullptr && std::find(opened_.begin(), opened_.end(), saved->address) == opened_.end()) {
        opened_.push_back(saved->address);
    }
}

void ManagerDialog::OnNew() {
    // The user can type an address, find no computer, and then add it.
    viewer::SavedConnection computer{names_.empty() ? searchText() : "", store_.defaults()};
    const auto& group = groups_[static_cast<std::size_t>(std::max(0, groupList_.GetCurSel()))];
    computer.group = group.value_or("");
    if (!editComputer(computer, computers_, store_.locked(), this)) return;
    if (names_.empty()) clearSearch();
    fillGroups();
    fillComputers(computer.name);
}

void ManagerDialog::OnEdit() {
    const viewer::SavedConnection* old = selected();
    if (old == nullptr) return;
    viewer::SavedConnection computer = *old;
    if (!editComputer(computer, computers_, store_.locked(), this)) return;
    fillGroups();
    fillComputers(computer.name);
}

void ManagerDialog::OnDelete() {
    const viewer::SavedConnection* old = selected();
    if (old == nullptr) return;
    const viewer::SavedConnection computer = *old;
    if (AfxMessageBox(toCString("Delete \"" + computer.name + "\" from the saved computers?"),
                      MB_YESNO | MB_ICONQUESTION) != IDYES) {
        return;
    }
    try {
        computers_.remove(computer.name);
        thumbnails_.remove(computer.address);
        wakeList_.remember(viewer::parseServerAddress(computer.address).endpoint, {});
        pictures_.erase(computer.address);
    } catch (const std::exception& error) {
        AfxMessageBox(toCString(error.what()));
    }
    // Do not show an empty list after the last result of a search.
    if (names_.size() == 1) clearSearch();
    fillGroups();
    fillComputers("");
}

void ManagerDialog::OnSearch() {
    search_.SetFocus();
    search_.SetSel(0, -1);
}

void ManagerDialog::setDetails(bool details) {
    list_.ModifyStyle(LVS_TYPEMASK, details ? LVS_REPORT : LVS_ICON);
    list_.Arrange(LVA_DEFAULT);
}

void ManagerDialog::OnPictures() {
    setDetails(false);
    removeFile(joinPath(settingsDirectory(), kViewFile));
}

void ManagerDialog::OnDetails() {
    setDetails(true);
    try {
        writeFile(joinPath(settingsDirectory(), kViewFile), kDetails);
    } catch (const std::exception& error) {
        AfxMessageBox(toCString(error.what()));
    }
}

void ManagerDialog::OnAbout() { AboutDialog(this).DoModal(); }

void ManagerDialog::OnInitMenuPopup(CMenu* menu, UINT index, BOOL system) {
    StyledDialog::OnInitMenuPopup(menu, index, system);
    if (system) return;
    const UINT state = MF_BYCOMMAND | (selected() == nullptr ? MF_GRAYED : MF_ENABLED);
    for (const UINT command : {ID_MANAGER_CONNECT, ID_MANAGER_EDIT, ID_MANAGER_DELETE}) {
        menu->EnableMenuItem(command, state);
    }
    const viewer::SavedConnection* const computer = selected();
    const bool canWake = computer != nullptr && !wakeList_.cards(viewer::parseServerAddress(computer->address).endpoint).empty();
    menu->EnableMenuItem(ID_MANAGER_WAKE, MF_BYCOMMAND | (canWake ? MF_ENABLED : MF_GRAYED));
    const bool details = (list_.GetStyle() & LVS_TYPEMASK) == LVS_REPORT;
    menu->CheckMenuRadioItem(ID_MANAGER_PICTURES, ID_MANAGER_DETAILS,
                             details ? ID_MANAGER_DETAILS : ID_MANAGER_PICTURES, MF_BYCOMMAND);
}

void ManagerDialog::OnContextMenu(CWnd* window, CPoint position) {
    if (window != &list_) return;
    if (position == CPoint(-1, -1)) {  // The user pushed the menu key.
        position = CPoint(scaled(kMargin), scaled(kMargin));
        list_.ClientToScreen(&position);
    }
    CMenu menu;
    menu.LoadMenu(IDR_COMPUTER);
    menu.GetSubMenu(0)->TrackPopupMenu(TPM_LEFTALIGN | TPM_RIGHTBUTTON, position.x, position.y, this);
}

}  // namespace solidvnc::gui
