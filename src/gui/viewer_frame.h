// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <afxwin.h>

#include <atomic>
#include <memory>
#include <optional>
#include <string>

#include "gui/chat_window.h"
#include "gui/files_window.h"
#include "gui/remote_view.h"
#include "gui/window_bars.h"
#include "gui/resource.h"
#include "viewer/connection_file.h"
#include "viewer/viewer_connection.h"

namespace solidvnc::gui {

/** The viewer window. It shows one remote computer. */
class ViewerFrame : public CFrameWnd {
public:
    /**
     * Keep the target.
     * @param target   The computer and the settings.
     * @param store    Has the gateway, and the settings that the user cannot change.
     */
    ViewerFrame(viewer::SavedConnection target, const viewer::SettingsStore& store);

    /**
     * Show the window, and return when the connection ends.
     * @return The cause of the end.
     * @throws std::invalid_argument  The address is not correct.
     */
    SessionResult run();

    /** Tell if the computer did not answer, and the program can start it. */
    bool canWake() const noexcept { return canWake_; }

protected:
    BOOL PreCreateWindow(CREATESTRUCT& create) override;
    BOOL PreTranslateMessage(MSG* message) override;
    void PostNcDestroy() override {}  // The object is not on the heap.
    afx_msg int OnCreate(CREATESTRUCT* create);
    afx_msg void OnClose();
    afx_msg void OnSetFocus(CWnd* old);
    afx_msg void OnActivate(UINT state, CWnd* other, BOOL minimized);
    afx_msg LRESULT OnNews(WPARAM, LPARAM);
    afx_msg LRESULT OnMenuKey(WPARAM, LPARAM);
    afx_msg void OnFullScreen();
    afx_msg void OnScaling(UINT command);
    afx_msg void OnViewOnly();
    afx_msg void OnCtrlAltDel();
    afx_msg void OnSendF8();
    afx_msg void OnChat();
    afx_msg void OnFiles();
    afx_msg void OnRecord();
    afx_msg void OnTimer(UINT_PTR timer);
    afx_msg void OnDropFiles(HDROP drop);
    afx_msg void OnInfo();
    afx_msg void OnUpdateFullScreen(CCmdUI* item);
    afx_msg void OnUpdateScaling(CCmdUI* item);
    afx_msg void OnUpdateViewOnly(CCmdUI* item);
    afx_msg void OnUpdateSendKeys(CCmdUI* item);
    afx_msg void OnUpdateChat(CCmdUI* item);
    afx_msg void OnUpdateFiles(CCmdUI* item);
    afx_msg void OnUpdateRecord(CCmdUI* item);
    DECLARE_MESSAGE_MAP()

private:
    // One function for each event of the connection.
    void handle(const viewer::event::Connected&);
    void handle(const viewer::event::SecurityKnown& event);
    void handle(const viewer::event::IdentityKnown& event);
    void handle(const viewer::event::TrustNeeded& event);
    void handle(const viewer::event::CredentialsNeeded& event);
    void handle(const viewer::event::BrowserNeeded& event);
    void handle(const viewer::event::BrowserDone&);
    void handle(const viewer::event::QuestionsNeeded& event);
    void handle(const viewer::event::NameChanged& event);
    void handle(const viewer::event::SizeChanged& event);
    void handle(const viewer::event::CursorChanged& event);
    void handle(const viewer::event::ClipboardChanged& event);
    void handle(const viewer::event::ChatChanged& event);
    void handle(const viewer::event::ChatReceived& event);
    void handle(const viewer::event::ChatSent& event);
    void handle(const viewer::event::FilesChanged& event);
    void handle(const viewer::event::Printed& event);
    void handle(const viewer::event::TransfersChanged&);
    void handle(const viewer::event::RecordingChanged& event);
    void handle(const viewer::event::OtherRecording& event);
    void handle(const viewer::event::Bell&);
    void handle(const viewer::event::Waking&);
    void handle(const viewer::event::Ended& event);

    /** Save a small picture of the screen for the connection manager, if the user wants it. */
    void updatePreview();

    /** Show the computer name and the menu key in the title bar. */
    void updateTitle();

    /** Get the space that the border and the title bar of the window need. */
    CSize borderSize() const;

    /** Get the size of the largest picture that this screen can show in its real size. */
    Size largestPicture() const;

    /**
     * Make the window as large as the remote screen, if this screen is large enough.
     * @param remote  The size of the remote screen.
     */
    void fitWindowTo(Size remote);

    /** Show or hide the notice about recordings. The remote screen keeps its size. */
    void showRecording();

    /**
     * Show a dialog of the sign-in. It closes also when the connection ends.
     * If the user cancels it, the connection ends.
     * @param dialog  The dialog.
     * @return True if the user gave an answer.
     */
    bool ask(CDialog& dialog);

    /**
     * Start or stop full screen.
     * @param on  True to start.
     */
    void setFullScreen(bool on);

    /** Send the local clipboard text if it changed. */
    void sendClipboard();

    viewer::SavedConnection target_;
    const viewer::SettingsStore& store_;
    std::unique_ptr<viewer::ViewerConnection> connection_;
    std::atomic<bool> newsPosted_{false};  ///< Prevents more than one message in the queue.
    RemoteView view_;
    ChatWindow chat_;
    FilesWindow files_;
    CDialog* question_ = nullptr;  ///< The dialog that waits for the user during the sign-in.
    NoticeBar notice_;
    PlayerBar player_;
    std::string recordingPath_;    ///< The file of the last recording.
    bool recording_ = false;       ///< This viewer records.
    bool printError_ = false;      ///< A message about a print job is on the screen.
    bool otherRecording_ = false;  ///< The other computer records.
    SecurityInfo security_;
    ServerIdentity identity_;
    std::string name_;
    std::string clipboard_;  ///< The last text that the two computers share.
    std::optional<SessionResult> result_;
    WINDOWPLACEMENT windowed_{};  ///< The position before full screen.
    bool connected_ = false;
    bool canWake_ = false;
    bool canChat_ = false;
    bool sized_ = false;
    bool fullScreen_ = false;
};

}  // namespace solidvnc::gui
