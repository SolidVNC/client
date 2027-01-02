// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <afxwin.h>
#include <afxcmn.h>

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "gui/resource.h"
#include "gui/style.h"
#include "viewer/computer_list.h"
#include "viewer/thumbnail.h"
#include "viewer/wake_list.h"

namespace solidvnc::gui {

/** The list of groups at the left side. It draws an icon before each name. */
class GroupList : public CListBox {
public:
    void DrawItem(DRAWITEMSTRUCT* item) override;
};

/** The search box. While it is empty, it shows what the user can type. */
class SearchBox : public CEdit {
protected:
    afx_msg void OnPaint();
    DECLARE_MESSAGE_MAP()
};

/**
 * The window of the connection manager. It shows the groups, and a small
 * picture of each saved computer.
 *
 * Each connection is a new process of this program. Thus a problem in one
 * connection has no effect on the others, and the user can close this window.
 */
class ManagerDialog : public StyledDialog {
public:
    /**
     * Make the window.
     * @param store      The settings of the user.
     * @param computers  The saved computers.
     */
    ManagerDialog(const viewer::SettingsStore& store, viewer::ComputerList& computers);

protected:
    BOOL OnInitDialog() override;
    BOOL PreTranslateMessage(MSG* message) override;
    void DoDataExchange(CDataExchange* exchange) override;
    void OnOK() override;
    afx_msg void OnPaint();
    afx_msg void OnSize(UINT type, int width, int height);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);
    afx_msg void OnActivate(UINT state, CWnd* other, BOOL minimized);
    afx_msg LRESULT OnReturned(WPARAM, LPARAM);
    afx_msg void OnInitMenuPopup(CMenu* menu, UINT index, BOOL system);
    afx_msg void OnContextMenu(CWnd* window, CPoint position);
    afx_msg void OnSearchChanged();
    afx_msg void OnGroupChanged();
    afx_msg void OnSelectionChanged(NMHDR* header, LRESULT* result);
    afx_msg void OnImageWanted(NMHDR* header, LRESULT* result);
    afx_msg void OnListKey(NMHDR* header, LRESULT* result);
    afx_msg void OnListDoubleClick(NMHDR* header, LRESULT* result);
    afx_msg void OnConnect();
    afx_msg void OnWake();
    afx_msg void OnNew();
    afx_msg void OnEdit();
    afx_msg void OnDelete();
    afx_msg void OnSearch();
    afx_msg void OnPictures();
    afx_msg void OnDetails();
    afx_msg void OnAbout();
    DECLARE_MESSAGE_MAP()

private:
    // The size of the pictures on a screen with 96 dots per inch.
    static constexpr int kPictureWidth = 128;
    static constexpr int kPictureHeight = 72;

    /**
     * Change a size to pixels. The factor is 1 for a screen with 96 dots per inch.
     * @param size  The size.
     */
    int scaled(int size) const;

    /** Put each control at its position in the window. */
    void layOut();

    /** Show the groups again, and keep the selection if that is possible. */
    void fillGroups();

    /**
     * Show the computers that agree with the search text and the group.
     * @param selected  The name of the computer to select. If the computers do
     *     not have it, the function selects the first one.
     */
    void fillComputers(const std::string& selected);

    /** Show the number of computers, and the address of the selected one. */
    void updateStatus();

    /**
     * Show pictures, or a table with the addresses and the groups.
     * @param details  True for the table.
     */
    void setDetails(bool details);

    /** Make the picture for a computer without a picture. */
    void addEmptyPicture();

    /** Delete the search text. The list of computers does not change yet. */
    void clearSearch();

    /** Get the text in the search box without spaces at its ends. */
    std::string searchText() const;

    /** Get the selected computer, or null. */
    const viewer::SavedConnection* selected() const;

    /**
     * Open the viewer window in a new process. DOS and the classic Mac
     * OS have only one process, thus the manager waits there until the
     * connection ends.
     * @param computer  The name of a saved computer, or an address.
     * @param wake      True to start the computer over the network first.
     */
    void connect(const std::string& computer, bool wake = false);

    /**
     * Remember that a viewer can make a new picture of a computer.
     * @param computer  The name of a saved computer, or an address.
     */
    void rememberOpened(const std::string& computer);

    /**
     * Get the number of the picture of a computer in the image list. If the
     * program did not read the file before, read it.
     * @param computer  The computer.
     */
    int pictureNumber(const viewer::SavedConnection& computer);

    /** Get the size of the pictures in pixels. */
    Size pictureSize() const { return {scaled(kPictureWidth), scaled(kPictureHeight)}; }

    /**
     * Put a picture in the image list.
     * @param number   The number to replace, or -1 to add one.
     * @param picture  The picture.
     * @return The number.
     */
    int setPicture(int number, const Framebuffer& picture);

    const viewer::SettingsStore& store_;
    viewer::ComputerList& computers_;
    viewer::ThumbnailStore thumbnails_;
    const viewer::WakeList wakeList_{viewer::wakeListPath()};
    GroupList groupList_;
    SearchBox search_;
    CListCtrl list_;
    CStatusBarCtrl status_;
    CImageList images_;
    std::vector<std::optional<std::string>> groups_;  ///< The group of each line. No value is for all computers.
    std::vector<std::string> names_;                  ///< The computer of each item.
    std::map<std::string, int> pictures_;             ///< The number of the picture for each address.
    std::vector<std::string> opened_;                 ///< The addresses that can have a new picture.
    CMenu menu_;
    HACCEL keys_ = nullptr;
    bool filling_ = false;  ///< The program changes the controls, not the user.
};

}  // namespace solidvnc::gui
