// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <afxcmn.h>

#include <string>
#include <vector>

#include "gui/side_window.h"
#include "viewer/viewer_connection.h"

namespace solidvnc::gui {

/** The window with the files that go to and come from the other computer. */
class FilesWindow : public SideWindow {
public:
    /**
     * Make the object.
     * @param parent  The window below this window.
     */
    explicit FilesWindow(CWnd* parent);

    /**
     * Use a connection.
     * @param connection  The connection, or null. It must exist until the next call.
     */
    void setConnection(viewer::ViewerConnection* connection) { connection_ = connection; }

    /**
     * Permit or stop new files.
     * @param on  True if the other computer accepts files.
     */
    void setAvailable(bool on);

    /** Tell if the other computer accepts files. */
    bool available() const { return available_; }

    /**
     * Show the changes of the transfers. The window opens, without the
     * keyboard, if the other computer offers a file.
     * @param computer  The name of the other computer, for the title.
     */
    void showChanges(const std::string& computer);

    /** Tell if the list has some transfers. */
    bool hasTransfers() const { return !transfers_.empty(); }

    /** Tell if there are transfers that did not end. */
    bool isBusy() const;

    /**
     * Send the files that the user dropped on a window.
     * @param computer  The name of the other computer, for the title.
     * @param drop      The files. The function releases them.
     */
    void sendDropped(const std::string& computer, HDROP drop);

protected:
    BOOL OnInitDialog() override;
    void OnOK() override {}  // The Return key must not close the window.
    void update() override;
    int firstControl() const override;

    afx_msg void OnSendFiles();
    afx_msg void OnSendFolder();
    afx_msg void OnAccept();
    afx_msg void OnAcceptAll();
    afx_msg void OnStop();
    afx_msg void OnClear();
    afx_msg void OnSelect(NMHDR* header, LRESULT* result);
    afx_msg void OnDropFiles(HDROP drop);
    DECLARE_MESSAGE_MAP()

private:
    /** Show transfers_ in the list. Only the lines that changed are drawn again. */
    void updateList();

    /** Let the buttons agree with the selected transfers. */
    void updateButtons();

    /** Get the selected transfers. */
    std::vector<FileTransfer> selected() const;

    viewer::ViewerConnection* connection_ = nullptr;
    bool available_ = false;
    std::vector<FileTransfer> transfers_;  ///< All transfers.
    std::vector<FileTransfer> shown_;      ///< The lines of the list.
    TransferNumber lastOffer_ = 0;         ///< The window opened already for this offer.
    CListCtrl list_;
};

}  // namespace solidvnc::gui
