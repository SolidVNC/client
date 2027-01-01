// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The bars of the viewer window, above and below the remote screen. The frame
// window moves the remote screen when a bar appears.
#pragma once

#include <afxcmn.h>
#include <afxext.h>

#include "viewer/viewer_connection.h"

namespace solidvnc::gui {

/** The base class of the bars. A dialog resource gives the height and the controls. */
class WindowBar : public CDialogBar {
public:
    /**
     * Show or hide the bar. The first call makes it.
     * @param on  True to show it.
     */
    void show(bool on);

protected:
    /**
     * Keep the resource.
     * @param frame     The viewer window.
     * @param resource  The number of the dialog resource.
     * @param style     CBRS_TOP or CBRS_BOTTOM.
     */
    WindowBar(CFrameWnd& frame, UINT resource, DWORD style) : frame_(frame), resource_(resource), style_(style) {}

    /** Prepare the controls. The function is called one time. */
    virtual void onCreated() {}

    /**
     * Put the controls in the bar after a change of its width.
     * @param width  The width in pixels.
     */
    virtual void arrange(int width) = 0;

    // MFC switches off the controls that have no command in the frame window.
    void OnUpdateCmdUI(CFrameWnd*, BOOL) override {}
    afx_msg void OnSize(UINT type, int width, int height);
    DECLARE_MESSAGE_MAP()

    CFrameWnd& frame_;

private:
    const UINT resource_;
    const DWORD style_;
};

/** Tells during all of the time that somebody records the session. */
class NoticeBar final : public WindowBar {
public:
    /**
     * Make the object.
     * @param frame  The viewer window.
     */
    explicit NoticeBar(CFrameWnd& frame);

    /**
     * Show the persons who record. The bar goes away if there are none.
     * @param here   True if the user of this viewer records.
     * @param there  True if the other computer records.
     */
    void setRecording(bool here, bool there);

protected:
    void arrange(int width) override;
    afx_msg HBRUSH OnCtlColor(CDC* dc, CWnd* window, UINT type);
    afx_msg BOOL OnEraseBkgnd(CDC* dc);
    DECLARE_MESSAGE_MAP()

private:
    CBrush background_;
};

/** The controls for a recording that the viewer plays. */
class PlayerBar final : public WindowBar {
public:
    /**
     * Make the object.
     * @param frame  The viewer window.
     */
    explicit PlayerBar(CFrameWnd& frame);

    /**
     * Use a connection.
     * @param connection  The connection, or null. It must exist until the next call.
     */
    void setConnection(viewer::ViewerConnection* connection) { connection_ = connection; }

    /** Make or end a pause. */
    void togglePause();

    /**
     * Go forward or back.
     * @param milliseconds  The time. A negative number goes back.
     */
    void skip(int milliseconds);

    /** Show the current time. */
    void update();

protected:
    void onCreated() override;
    void arrange(int width) override;
    afx_msg void OnPause();
    afx_msg void OnSpeed();
    afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* bar);
    DECLARE_MESSAGE_MAP()

private:
    viewer::ViewerConnection* connection_ = nullptr;
    CSliderCtrl slider_;
};

}  // namespace solidvnc::gui
