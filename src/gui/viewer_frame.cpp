// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/viewer_frame.h"

#include <afxdlgs.h>

#include <algorithm>
#include <ctime>
#include <utility>

#include "gui/clipboard.h"
#include "gui/dialogs.h"
#include "gui/sign_in_dialogs.h"
#include "gui/text.h"
#include "solidvnc/base/files.h"
#include "solidvnc/record/recording_file.h"
#include "viewer/text_lines.h"
#include "viewer/thumbnail.h"
#include "viewer/wake_list.h"

namespace solidvnc::gui {
namespace {

/** The connection posts this message when there is something new. */
constexpr UINT kNewsMessage = WM_APP + 2;

/** The menu command of each scale mode, in the sequence of the enumeration. */
constexpr UINT kScalingCommands[] = {ID_VIEWER_FIT, ID_VIEWER_ACTUAL, ID_VIEWER_RESIZE};

/**
 * Get the work area of the monitor that shows a window.
 * @param window  The window.
 * @param full    True to include the taskbar.
 */
CRect monitorArea(const CWnd& window, bool full) {
#if WINVER >= 0x0500 || !defined(_WIN32)
    MONITORINFO info{};
    info.cbSize = sizeof info;
    if (GetMonitorInfo(MonitorFromWindow(window.m_hWnd, MONITOR_DEFAULTTONEAREST), &info)) {
        return full ? info.rcMonitor : info.rcWork;
    }
#else
    static_cast<void>(window);  // Windows 95 has only one monitor.
#endif
    CRect area(0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    if (!full) SystemParametersInfo(SPI_GETWORKAREA, 0, &area, 0);
    return area;
}

/** Shows the time of the recording that the viewer plays. */
constexpr UINT_PTR kPlayerTimer = 1;
constexpr UINT kPlayerInterval = 250;  ///< In milliseconds.

/** The arrow keys move a recording by this time in milliseconds. */
constexpr int kSkip = 10000;

}  // namespace

BEGIN_MESSAGE_MAP(ViewerFrame, CFrameWnd)
    ON_WM_CREATE()
    ON_WM_CLOSE()
    ON_WM_SETFOCUS()
    ON_WM_ACTIVATE()
    ON_MESSAGE(kNewsMessage, OnNews)
    ON_MESSAGE(kMenuKeyMessage, OnMenuKey)
    ON_COMMAND(ID_VIEWER_FULL_SCREEN, OnFullScreen)
    ON_COMMAND_RANGE(ID_VIEWER_FIT, ID_VIEWER_RESIZE, OnScaling)
    ON_COMMAND(ID_VIEWER_VIEW_ONLY, OnViewOnly)
    ON_COMMAND(ID_VIEWER_CTRL_ALT_DEL, OnCtrlAltDel)
    ON_COMMAND(ID_VIEWER_SEND_F8, OnSendF8)
    ON_COMMAND(ID_VIEWER_CHAT, OnChat)
    ON_COMMAND(ID_VIEWER_FILES, OnFiles)
    ON_COMMAND(ID_VIEWER_RECORD, OnRecord)
    ON_WM_DROPFILES()
    ON_WM_TIMER()
    ON_COMMAND(ID_VIEWER_INFO, OnInfo)
    ON_COMMAND(ID_VIEWER_CLOSE, OnClose)
    ON_UPDATE_COMMAND_UI(ID_VIEWER_FULL_SCREEN, OnUpdateFullScreen)
    ON_UPDATE_COMMAND_UI_RANGE(ID_VIEWER_FIT, ID_VIEWER_RESIZE, OnUpdateScaling)
    ON_UPDATE_COMMAND_UI(ID_VIEWER_VIEW_ONLY, OnUpdateViewOnly)
    ON_UPDATE_COMMAND_UI(ID_VIEWER_CTRL_ALT_DEL, OnUpdateSendKeys)
    ON_UPDATE_COMMAND_UI(ID_VIEWER_SEND_F8, OnUpdateSendKeys)
    ON_UPDATE_COMMAND_UI(ID_VIEWER_CHAT, OnUpdateChat)
    ON_UPDATE_COMMAND_UI(ID_VIEWER_FILES, OnUpdateFiles)
    ON_UPDATE_COMMAND_UI(ID_VIEWER_RECORD, OnUpdateRecord)
END_MESSAGE_MAP()

ViewerFrame::ViewerFrame(viewer::SavedConnection target, const viewer::SettingsStore& store)
    : target_(std::move(target)), store_(store),
      chat_(this, [this](const std::string& text) { connection_->sendChat(text); }), files_(this),
      notice_(*this), player_(*this) {}

SessionResult ViewerFrame::run() {
    name_ = target_.label();
    if (!Create(nullptr, _T("SolidVNC"), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CRect(0, 0, 640, 480))) {
        AfxThrowResourceException();
    }
    const HICON icon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
    SetIcon(icon, TRUE);
    SetIcon(icon, FALSE);
    updateTitle();
    view_.setScaling(target_.options.scaling);
    CString message;
    message.Format(target_.recording ? _T("Opening %s...") : _T("Connecting to %s..."), static_cast<const TCHAR*>(toCString(target_.address)));
    view_.setMessage(message);
    CenterWindow();
    ShowWindow(SW_SHOW);
    UpdateWindow();
    try {
        viewer::ServerTrust trust(viewer::knownServersPath());
        viewer::LocalParts parts;
        parts.gateway = store_.gateway();
        parts.wakeList = viewer::wakeListPath();
        connection_ = std::make_unique<viewer::ViewerConnection>(target_, std::move(trust), [this, window = m_hWnd] {
            if (!newsPosted_.exchange(true)) ::PostMessage(window, kNewsMessage, 0, 0);
        }, largestPicture(), std::move(parts));
        view_.setConnection(connection_.get());
        files_.setConnection(connection_.get());
        player_.setConnection(connection_.get());
        RunModalLoop();
    } catch (...) {
        DestroyWindow();
        throw;
    }
    updatePreview();
    view_.setConnection(nullptr);
    files_.setConnection(nullptr);
    player_.setConnection(nullptr);
    ShowWindow(SW_HIDE);  // The connection can wait for the printer.
    connection_.reset();
    DestroyWindow();
    // There is no result if the user closed the window.
    return result_.value_or(SessionResult{});
}

BOOL ViewerFrame::PreTranslateMessage(MSG* message) {
    if (message->message == WM_KEYDOWN && message->wParam == VK_F8 && GetFocus() != &view_) {
        // The user pushed a control in a bar. The key must open the menu also then.
        view_.SetFocus();
        view_.SendMessage(WM_KEYDOWN, message->wParam, message->lParam);
        return TRUE;
    }
    // A recording gets no keys. Thus the view can use them to control the player.
    if (target_.recording && message->message == WM_KEYDOWN && GetFocus() == &view_) {
        switch (message->wParam) {
            case VK_SPACE: player_.togglePause(); return TRUE;
            case VK_LEFT: player_.skip(-kSkip); return TRUE;
            case VK_RIGHT: player_.skip(kSkip); return TRUE;
            default: break;
        }
    }
    return CFrameWnd::PreTranslateMessage(message);
}

BOOL ViewerFrame::PreCreateWindow(CREATESTRUCT& create) {
    if (!CFrameWnd::PreCreateWindow(create)) return FALSE;
    // MFC adds a sunken border. It covers pixels in full screen.
    create.dwExStyle &= ~static_cast<DWORD>(WS_EX_CLIENTEDGE);
    return TRUE;
}

int ViewerFrame::OnCreate(CREATESTRUCT* create) {
    if (CFrameWnd::OnCreate(create) == -1) return -1;
    if (!view_.create(this)) return -1;
    DragAcceptFiles(TRUE);
    return 0;
}

void ViewerFrame::OnClose() {
    const TCHAR* const question = _T("The files are not complete. Do you want to close the connection?\n\n")
                                  _T("You can send the same files again later, and they continue.");
    constexpr UINT kStyle = MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2;
    if (files_.isBusy() && MessageBox(question, _T("SolidVNC"), kStyle) != IDYES) return;
    EndModalLoop(IDCANCEL);
}

void ViewerFrame::OnSetFocus(CWnd*) { view_.SetFocus(); }

void ViewerFrame::OnActivate(UINT state, CWnd* other, BOOL minimized) {
    CFrameWnd::OnActivate(state, other, minimized);
    // The user can copy text only in a different window. Thus examine the
    // clipboard when this window becomes active.
    if (state != WA_INACTIVE) sendClipboard();
}

LRESULT ViewerFrame::OnNews(WPARAM, LPARAM) {
    newsPosted_ = false;
    if (!connection_) return 0;
    for (const viewer::Event& item : connection_->takeEvents()) {
        std::visit([this](const auto& event) { handle(event); }, item);
        if (result_) return 0;
    }
    view_.showDamage(connection_->picture().takeDamage());
    return 0;
}

void ViewerFrame::handle(const viewer::event::Connected&) {
    connected_ = true;
    view_.setMessage(_T(""));
    if (target_.recording) {
        player_.show(true);
        SetTimer(kPlayerTimer, kPlayerInterval, nullptr);
    }
    if (target_.options.fullScreen) setFullScreen(true);
    updateTitle();
    // The clipboard can have a secret from before the connection. Send that
    // text only to a computer with an identity that the user accepted.
    if (security_.identified) sendClipboard();
    else clipboard_ = readClipboard(*this).value_or("");
}

void ViewerFrame::handle(const viewer::event::SecurityKnown& event) { security_ = event.security; }

void ViewerFrame::handle(const viewer::event::IdentityKnown& event) { identity_ = event.identity; }

bool ViewerFrame::ask(CDialog& dialog) {
    question_ = &dialog;
    const INT_PTR answer = dialog.DoModal();
    question_ = nullptr;
    if (answer != IDOK && !result_) EndModalLoop(IDCANCEL);
    return answer == IDOK;
}

void ViewerFrame::handle(const viewer::event::TrustNeeded& event) {
    const bool gateway = !event.gateway.empty();
    IdentityDialog dialog(event.question, event.identity, gateway ? event.gateway : target_.address, gateway, this);
    if (ask(dialog)) connection_->answerTrust(true);
}

void ViewerFrame::handle(const viewer::event::CredentialsNeeded& event) {
    PasswordDialog dialog(event.request, this);
    if (!ask(dialog)) return;
    if (dialog.service()) connection_->signInWith(*dialog.service());
    else connection_->answerCredentials(dialog.takeCredentials());
}

void ViewerFrame::handle(const viewer::event::BrowserNeeded& event) {
    BrowserDialog dialog(event.address, event.service, this);
    ask(dialog);
}

void ViewerFrame::handle(const viewer::event::BrowserDone&) {
    if (question_ != nullptr) question_->EndDialog(IDOK);
    SetForegroundWindow();  // The web browser is in front of the viewer.
}

void ViewerFrame::handle(const viewer::event::QuestionsNeeded& event) {
    QuestionsDialog dialog(event.request, target_.name.empty() ? target_.address : target_.name, this);
    if (ask(dialog)) connection_->answerQuestions(dialog.takeAnswers());
}

void ViewerFrame::handle(const viewer::event::NameChanged& event) {
    // The user selected the name of a saved computer.
    if (!event.name.empty() && target_.name.empty()) name_ = event.name;
    updateTitle();
}

void ViewerFrame::handle(const viewer::event::SizeChanged& event) {
    view_.setRemoteSize(event.size);
    // Only the first size sets the window. Later, the user selects the size.
    if (!std::exchange(sized_, true)) fitWindowTo(event.size);
}

void ViewerFrame::handle(const viewer::event::CursorChanged& event) {
    view_.setCursorImage(event.cursor);
}

void ViewerFrame::handle(const viewer::event::ClipboardChanged& event) {
    if (!target_.options.clipboard || event.text == clipboard_) return;
    clipboard_ = event.text;
    writeClipboard(*this, clipboard_);
}

void ViewerFrame::handle(const viewer::event::ChatChanged& event) {
    canChat_ = event.available;
    chat_.setAvailable(canChat_);
}

void ViewerFrame::handle(const viewer::event::ChatReceived& event) {
    chat_.add(name_, event.sender.empty() ? name_ : event.sender, event.text);
}

void ViewerFrame::handle(const viewer::event::ChatSent& event) {
    chat_.add(name_, event.sent ? "You" : "You (not sent)", event.text);
}

void ViewerFrame::handle(const viewer::event::FilesChanged& event) { files_.setAvailable(event.canSend); }

void ViewerFrame::handle(const viewer::event::TransfersChanged&) { files_.showChanges(name_); }

void ViewerFrame::handle(const viewer::event::Printed& event) {
    // A server can send many jobs. Do not show a second message at the same time.
    if (event.error.empty() || printError_) return;
    printError_ = true;
    AfxMessageBox(toCString("SolidVNC could not print \"" + event.title + "\".\n\n" + event.error));
    printError_ = false;
}

void ViewerFrame::handle(const viewer::event::RecordingChanged& event) {
    using Step = viewer::event::RecordingStep;
    recording_ = event.step == Step::Started;
    showRecording();
    switch (event.step) {
        case Step::Started:
        case Step::Ended: return;
        case Step::NotPermitted:
            AfxMessageBox(_T("The other computer does not permit a recording."));
            return;
        case Step::Failed: AfxMessageBox(toCString(event.message)); return;
        case Step::TellPeople: break;
    }
    const TCHAR* const question = _T("SolidVNC cannot tell the people at the other computer about the recording.\n\n")
                                  _T("Did you tell them?");
    if (AfxMessageBox(question, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) {
        connection_->startRecording(recordingPath_, true);
    }
}

void ViewerFrame::handle(const viewer::event::OtherRecording& event) {
    otherRecording_ = event.on;
    showRecording();
}

void ViewerFrame::handle(const viewer::event::Bell&) { MessageBeep(MB_OK); }

void ViewerFrame::handle(const viewer::event::Waking&) {
    view_.setMessage(toCString("Starting " + target_.address + ". This can take two minutes..."));
}

void ViewerFrame::handle(const viewer::event::Ended& event) {
    result_ = event.result;
    canWake_ = event.canWake;
    if (question_ != nullptr) question_->EndDialog(IDCANCEL);
    EndModalLoop(IDOK);
}

void ViewerFrame::updatePreview() {
    if (target_.name.empty() || !target_.options.preview || !sized_) return;
    try {
        const viewer::ThumbnailStore store(viewer::thumbnailDirectory());
        connection_->picture().read([&](const Framebuffer& picture) { store.save(target_.address, picture); });
    } catch (const std::exception&) {
        // The connection was good. A missing picture is not worth a message.
    }
}

void ViewerFrame::updateTitle() {
    std::string title = name_ + " - SolidVNC";
    if (connected_) {
        if (target_.options.viewOnly) title += " [view only]";
        title += " (F8 opens the menu)";
    }
    SetWindowText(toCString(title));
}

CSize ViewerFrame::borderSize() const {
    CRect client;
    CRect window;
    view_.GetClientRect(client);
    GetWindowRect(window);
    return {window.Width() - client.Width(), window.Height() - client.Height()};
}

Size ViewerFrame::largestPicture() const {
    const bool full = target_.options.fullScreen;
    const CRect screen = monitorArea(*this, full);
    const CSize border = full ? CSize(0, 0) : borderSize();
    return {static_cast<int>(screen.Width() - border.cx), static_cast<int>(screen.Height() - border.cy)};
}

void ViewerFrame::fitWindowTo(Size remote) {
    if (fullScreen_ || IsZoomed() || IsIconic()) return;
    const CRect screen = monitorArea(*this, false);
    const CSize border = borderSize();
    const int width = std::min<int>(screen.Width(), remote.width + border.cx);
    const int height = std::min<int>(screen.Height(), remote.height + border.cy);
    SetWindowPos(nullptr, screen.left + (screen.Width() - width) / 2,
                 screen.top + (screen.Height() - height) / 2, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

void ViewerFrame::showRecording() {
    CRect before;
    view_.GetWindowRect(before);
    notice_.setRecording(recording_, otherRecording_);
    if (fullScreen_ || IsZoomed() || IsIconic()) return;
    CRect after;
    view_.GetWindowRect(after);
    CRect window;
    GetWindowRect(window);
    const int height = std::min<int>(monitorArea(*this, false).Height(), window.Height() + before.Height() - after.Height());
    SetWindowPos(nullptr, 0, 0, window.Width(), height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void ViewerFrame::setFullScreen(bool on) {
    if (on == fullScreen_) return;
    fullScreen_ = on;
    constexpr DWORD kBorder = WS_OVERLAPPEDWINDOW;
    constexpr UINT kFlags = SWP_FRAMECHANGED | SWP_NOOWNERZORDER;
    if (on) {
        windowed_.length = sizeof windowed_;
        GetWindowPlacement(&windowed_);
        ModifyStyle(kBorder, 0);
        const CRect area = monitorArea(*this, true);
        SetWindowPos(&CWnd::wndTop, area.left, area.top, area.Width(), area.Height(), kFlags);
    } else {
        ModifyStyle(0, kBorder);
        SetWindowPlacement(&windowed_);
        SetWindowPos(nullptr, 0, 0, 0, 0, kFlags | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
    }
}

void ViewerFrame::sendClipboard() {
    if (!connected_ || !connection_ || !target_.options.clipboard) return;
    const auto text = readClipboard(*this);
    if (!text || *text == clipboard_) return;
    clipboard_ = *text;
    connection_->sendClipboard(clipboard_);
}

LRESULT ViewerFrame::OnMenuKey(WPARAM, LPARAM) {
    CMenu menu;
    menu.LoadMenu(IDR_MAINFRAME);
    CPoint position(0, 0);
    view_.ClientToScreen(&position);
    // The frame calls the OnUpdate functions before the menu opens.
    menu.GetSubMenu(0)->TrackPopupMenu(TPM_LEFTALIGN | TPM_RIGHTBUTTON, position.x + 8, position.y + 8, this);
    return 0;
}

void ViewerFrame::OnFullScreen() { setFullScreen(!fullScreen_); }

void ViewerFrame::OnScaling(UINT command) {
    const auto* found = std::find(std::begin(kScalingCommands), std::end(kScalingCommands), command);
    target_.options.scaling = static_cast<viewer::ScaleMode>(found - std::begin(kScalingCommands));
    view_.setScaling(target_.options.scaling);
}

void ViewerFrame::OnViewOnly() {
    bool& viewOnly = target_.options.viewOnly;
    viewOnly = !viewOnly;
    connection_->setViewOnly(viewOnly);
    updateTitle();
}

void ViewerFrame::OnCtrlAltDel() {
    connection_->sendKeys({viewer::keysym::kControlLeft, viewer::keysym::kAltLeft, viewer::keysym::kDelete});
}

void ViewerFrame::OnSendF8() { connection_->sendKeys({viewer::keysym::kF8}); }

void ViewerFrame::OnChat() { chat_.open(name_); }

void ViewerFrame::OnFiles() { files_.open(name_); }

void ViewerFrame::OnDropFiles(HDROP drop) { files_.sendDropped(name_, drop); }

void ViewerFrame::OnRecord() {
    if (recording_) {
        connection_->stopRecording();
        return;
    }
    const std::time_t now = std::time(nullptr);
    const CString name = toCString(viewer::recordingName(name_, *std::localtime(&now)));
    CFileDialog dialog(FALSE, _T("svr"), name, OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST,
                       _T("SolidVNC recordings (*.svr)|*.svr||"), this);
    if (dialog.DoModal() != IDOK || result_) return;
    recordingPath_ = fromCString(dialog.GetPathName());
    removeFile(recordingPath_);  // The dialog asked about an old file.
    connection_->startRecording(recordingPath_, false);
}

void ViewerFrame::OnTimer(UINT_PTR timer) {
    if (timer == kPlayerTimer) player_.update();
    else CFrameWnd::OnTimer(timer);
}

void ViewerFrame::OnInfo() {
    InformationDialog({name_, target_.address, view_.remoteSize(), security_, identity_, connection_->path()}, this).DoModal();
}

void ViewerFrame::OnUpdateFullScreen(CCmdUI* item) { item->SetCheck(fullScreen_ ? 1 : 0); }

void ViewerFrame::OnUpdateScaling(CCmdUI* item) {
    item->Enable(!store_.locked().has("scaling"));
    item->SetRadio(item->m_nID == kScalingCommands[static_cast<int>(target_.options.scaling)]);
}

void ViewerFrame::OnUpdateViewOnly(CCmdUI* item) {
    item->Enable(!store_.locked().has("view-only"));
    item->SetCheck(target_.options.viewOnly ? 1 : 0);
}

void ViewerFrame::OnUpdateSendKeys(CCmdUI* item) { item->Enable(!target_.options.viewOnly && !target_.recording); }

void ViewerFrame::OnUpdateChat(CCmdUI* item) { item->Enable(canChat_); }

void ViewerFrame::OnUpdateRecord(CCmdUI* item) {
    item->Enable(connected_ && !target_.recording);
    if (recording_) item->SetText(_T("&End the recording"));
}

void ViewerFrame::OnUpdateFiles(CCmdUI* item) { item->Enable(files_.available() || files_.hasTransfers()); }

}  // namespace solidvnc::gui
