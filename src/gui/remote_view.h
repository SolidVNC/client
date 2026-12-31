// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <afxwin.h>

#include <vector>

#include "viewer/keyboard.h"
#include "viewer/scaler.h"
#include "viewer/view_layout.h"
#include "viewer/viewer_connection.h"

namespace solidvnc::gui {

/** The view sends this message to its parent when the user pushes the menu key (F8). */
inline constexpr UINT kMenuKeyMessage = WM_APP + 1;

/** Shows the remote screen, and sends the keys and the mouse to the server. */
class RemoteView : public CWnd {
public:
    RemoteView();
    ~RemoteView() override;

    /**
     * Make the window.
     * @param parent  The frame window.
     */
    BOOL create(CWnd* parent);

    /**
     * Set the connection to use.
     * @param connection  The connection, or null. It must exist until the next call.
     */
    void setConnection(viewer::ViewerConnection* connection);

    /**
     * Show a text in place of the picture.
     * @param text  The text. An empty text shows the picture.
     */
    void setMessage(const CString& text);

    /**
     * Set the size of the remote screen.
     * @param size  The size.
     */
    void setRemoteSize(Size size);

    /** Get the size of the remote screen. */
    Size remoteSize() const noexcept { return remote_; }

    /**
     * Select how the picture fits in the window.
     * @param mode  The mode.
     */
    void setScaling(viewer::ScaleMode mode);

    /**
     * Set the shape of the remote mouse pointer.
     * @param cursor  The shape.
     */
    void setCursorImage(const CursorImage& cursor);

    /**
     * Draw the areas that changed.
     * @param damage  The areas of the remote picture.
     */
    void showDamage(const std::vector<Rect>& damage);

protected:
    LRESULT WindowProc(UINT message, WPARAM wParam, LPARAM lParam) override;
    BOOL PreCreateWindow(CREATESTRUCT& create) override;
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC* dc);
    afx_msg void OnSize(UINT type, int width, int height);
    afx_msg void OnTimer(UINT_PTR timer);
    afx_msg void OnKillFocus(CWnd* next);
    afx_msg BOOL OnSetCursor(CWnd* window, UINT hit, UINT message);
    afx_msg void OnHScroll(UINT code, UINT position, CScrollBar* bar);
    afx_msg void OnVScroll(UINT code, UINT position, CScrollBar* bar);
    DECLARE_MESSAGE_MAP()

private:
    /**
     * Use a mouse message.
     * @param message  The message number.
     * @param wParam   The buttons.
     * @param lParam   The position.
     */
    void onMouse(UINT message, WPARAM wParam, LPARAM lParam);

    /**
     * Use a message of the mouse wheel.
     * @param horizontal  True for a wheel that goes left and right.
     * @param wParam      The movement and the buttons.
     * @param lParam      The position on the screen.
     */
    void onWheel(bool horizontal, WPARAM wParam, LPARAM lParam);

    /**
     * Use a message for a key that goes down.
     * @param wParam  The key.
     * @param lParam  The scan code.
     */
    void onKeyDown(WPARAM wParam, LPARAM lParam);

    /**
     * Get the characters that a key makes. They are in the message queue.
     * @param key  The key.
     */
    viewer::KeyText readKeyText(const viewer::KeyMessage& key);

    /**
     * Change the character of a WM_CHAR message to Unicode.
     * @param value  The data of the message.
     * @return The character, or 0 if a second message must follow.
     */
    char32_t decodeCharacter(WPARAM value);

    /** Calculate the layout and the scroll bars again. */
    void updateLayout();

    /**
     * Move the picture with a scroll bar.
     * @param bar   SB_HORZ or SB_VERT.
     * @param code  The scroll action.
     */
    void scroll(int bar, UINT code);

    /**
     * Draw a part of the picture.
     * @param dc    The destination.
     * @param area  The part of the window to draw.
     */
    void drawPicture(CDC& dc, const Rect& area);

    /** Get the size of the client area. */
    Size clientSize() const;

    /** Get the size of the client area together with the scroll bars. */
    Size fullSize() const;

    /** Release the keys and the buttons on the server. */
    void releaseInput();

    viewer::ViewerConnection* connection_ = nullptr;
    viewer::ViewLayout layout_;
    viewer::Scaler scaler_;
    viewer::KeyTranslator keys_;
    viewer::ScaleMode scaling_ = viewer::ScaleMode::Fit;
    Size remote_;
    CString message_;
    HCURSOR defaultCursor_;           ///< A small dot, which shows also if the server draws a pointer.
    HCURSOR remoteCursor_ = nullptr;  ///< The shape from the server.
    Point pointer_;
    std::uint8_t buttons_ = 0;
    int wheel_ = 0;  ///< The wheel movement that is less than one step.
    [[maybe_unused]] char32_t highSurrogate_ = 0;  ///< Only Unicode programs get two halves.
};

}  // namespace solidvnc::gui
