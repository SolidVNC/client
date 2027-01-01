// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/files_window.h"

#include <afxdlgs.h>
#include <shlobj.h>

#include <algorithm>

#include "gui/resource.h"
#include "gui/text.h"
#include "viewer/transfer_list.h"
#include "viewer/unicode.h"

namespace solidvnc::gui {
namespace {

/** The columns of the list. */
enum Column { kName, kDirection, kStatus };

/** The space for the paths of the files that the user selects at one time, in characters. */
constexpr DWORD kPathsLength = 32000;

}  // namespace

BEGIN_MESSAGE_MAP(FilesWindow, SideWindow)
    ON_BN_CLICKED(IDC_FILES_SEND, OnSendFiles)
    ON_BN_CLICKED(IDC_FILES_SEND_FOLDER, OnSendFolder)
    ON_BN_CLICKED(IDC_FILES_ACCEPT, OnAccept)
    ON_BN_CLICKED(IDC_FILES_ACCEPT_ALL, OnAcceptAll)
    ON_BN_CLICKED(IDC_FILES_STOP, OnStop)
    ON_BN_CLICKED(IDC_FILES_CLEAR, OnClear)
    ON_NOTIFY(LVN_ITEMCHANGED, IDC_FILES_LIST, OnSelect)
    ON_WM_DROPFILES()
END_MESSAGE_MAP()

FilesWindow::FilesWindow(CWnd* parent) : SideWindow(IDD_FILES, parent, _T("Files")) {}

BOOL FilesWindow::OnInitDialog() {
    SideWindow::OnInitDialog();
    setFont(fonts_.heading, {IDC_FILES_HEADING});
    list_.SubclassDlgItem(IDC_FILES_LIST, this);
    list_.SetExtendedStyle(LVS_EX_FULLROWSELECT);
    CRect area;
    list_.GetClientRect(area);
    const int width = area.Width() - GetSystemMetrics(SM_CXVSCROLL);
    list_.InsertColumn(kName, _T("Name"), LVCFMT_LEFT, width * 42 / 100);
    list_.InsertColumn(kDirection, _T("Direction"), LVCFMT_LEFT, width * 16 / 100);
    list_.InsertColumn(kStatus, _T("Condition"), LVCFMT_LEFT, width * 42 / 100);
    shown_.clear();
    DragAcceptFiles(TRUE);
    return FALSE;
}

int FilesWindow::firstControl() const { return available_ ? IDC_FILES_SEND : IDC_FILES_LIST; }

void FilesWindow::setAvailable(bool on) {
    available_ = on;
    if (m_hWnd != nullptr) updateButtons();
}

bool FilesWindow::isBusy() const { return std::ranges::any_of(transfers_, viewer::isPending); }

void FilesWindow::showChanges(const std::string& computer) {
    transfers_ = connection_->transfers();
    TransferNumber offer = 0;
    for (const FileTransfer& item : transfers_) {
        if (item.step == TransferStep::Question) offer = item.number;
    }
    if (offer > lastOffer_) {
        lastOffer_ = offer;
        openQuietly(computer);
    } else if (m_hWnd != nullptr) {
        update();
    }
}

void FilesWindow::update() {
    updateList();
    SetDlgItemText(IDC_FILES_SUMMARY, toCString(viewer::transferSummary(transfers_)));
    updateButtons();
}

void FilesWindow::updateList() {
    const std::vector<FileTransfer> next = viewer::shownTransfers(transfers_);
    // The two lists have the sequence of the numbers. Thus one pass finds the
    // lines to remove, to add and to change.
    for (std::size_t row = 0; row < next.size() || row < shown_.size();) {
        const int line = static_cast<int>(row);
        if (row < shown_.size() && (row >= next.size() || shown_[row].number < next[row].number)) {
            shown_.erase(shown_.begin() + line);
            list_.DeleteItem(line);
            continue;
        }
        const FileTransfer& item = next[row];
        if (row >= shown_.size() || item.number < shown_[row].number) {
            shown_.insert(shown_.begin() + line, item);
            list_.InsertItem(line, toCString(viewer::printable(item.name)));
            list_.SetItemText(line, kDirection, item.print ? _T("Print") : item.outgoing ? _T("Send") : _T("Receive"));
        } else if (shown_[row] == item) {
            ++row;
            continue;
        }
        shown_[row] = item;
        list_.SetItemText(line, kStatus, toCString(viewer::transferStatus(item)));
        ++row;
    }
}

std::vector<FileTransfer> FilesWindow::selected() const {
    std::vector<FileTransfer> result;
    for (int line = -1; (line = list_.GetNextItem(line, LVNI_SELECTED)) >= 0;) {
        if (static_cast<std::size_t>(line) < shown_.size()) result.push_back(shown_[static_cast<std::size_t>(line)]);
    }
    return result;
}

void FilesWindow::updateButtons() {
    const auto isOffer = [](const FileTransfer& item) { return item.step == TransferStep::Question; };
    const std::vector<FileTransfer> items = selected();
    const auto enable = [this](int control, bool on) { GetDlgItem(control)->EnableWindow(on); };
    enable(IDC_FILES_SEND, available_);
    enable(IDC_FILES_SEND_FOLDER, available_);
    enable(IDC_FILES_ACCEPT, std::ranges::any_of(items, isOffer));
    enable(IDC_FILES_ACCEPT_ALL, std::ranges::any_of(transfers_, isOffer));
    enable(IDC_FILES_STOP, std::ranges::any_of(items, viewer::isPending));
    enable(IDC_FILES_CLEAR, !std::ranges::all_of(transfers_, viewer::isPending));
    // The same button refuses an offered file.
    const bool refuses = !items.empty() && std::ranges::all_of(items, isOffer);
    SetDlgItemText(IDC_FILES_STOP, refuses ? _T("&Refuse") : _T("S&top"));
}

void FilesWindow::OnSelect(NMHDR*, LRESULT* result) {
    updateButtons();
    *result = 0;
}

void FilesWindow::OnSendFiles() {
    CFileDialog dialog(TRUE, nullptr, nullptr, OFN_ALLOWMULTISELECT | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY,
                       _T("All files|*.*||"), this);
    std::vector<TCHAR> paths(kPathsLength);
    dialog.m_ofn.lpstrFile = paths.data();
    dialog.m_ofn.nMaxFile = kPathsLength;
    if (dialog.DoModal() != IDOK) return;
    std::vector<std::string> files;
    for (POSITION position = dialog.GetStartPosition(); position != nullptr;) {
        files.push_back(fromCString(dialog.GetNextPathName(position)));
    }
    connection_->sendFiles(std::move(files));
}

void FilesWindow::OnSendFolder() {
    BROWSEINFO question{};
    question.hwndOwner = m_hWnd;
    question.lpszTitle = _T("Select the folder to send.");
    question.ulFlags = BIF_RETURNONLYFSDIRS;
    ITEMIDLIST* const folder = ::SHBrowseForFolder(&question);
    if (folder == nullptr) return;
    TCHAR path[MAX_PATH] = _T("");
    const bool good = ::SHGetPathFromIDList(folder, path) != FALSE;
    ::CoTaskMemFree(folder);
    if (good) connection_->sendFiles({fromCString(path)});
}

void FilesWindow::sendDropped(const std::string& computer, HDROP drop) {
    std::vector<std::string> files;
    const UINT count = ::DragQueryFile(drop, 0xFFFFFFFF, nullptr, 0);
    for (UINT i = 0; i < count; ++i) {
        CString path;
        const UINT length = ::DragQueryFile(drop, i, nullptr, 0);
        ::DragQueryFile(drop, i, path.GetBuffer(static_cast<int>(length) + 1), length + 1);
        path.ReleaseBuffer();
        files.push_back(fromCString(path));
    }
    ::DragFinish(drop);
    if (!available_) {
        MessageBeep(MB_ICONWARNING);
        return;
    }
    connection_->sendFiles(std::move(files));
    openQuietly(computer);
}

void FilesWindow::OnDropFiles(HDROP drop) {
    // The parent knows the name of the computer.
    GetParent()->SendMessage(WM_DROPFILES, reinterpret_cast<WPARAM>(drop));
}

void FilesWindow::OnAccept() {
    for (const FileTransfer& item : selected()) connection_->acceptFile(item.number);
}

void FilesWindow::OnAcceptAll() { connection_->acceptAllFiles(); }

void FilesWindow::OnStop() {
    for (const FileTransfer& item : selected()) connection_->stopFile(item.number);
}

void FilesWindow::OnClear() { connection_->clearTransfers(); }

}  // namespace solidvnc::gui
