// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The appearance that the windows share: a light band with the logo, a white
// body, large headings, gray line icons and blue links.
// docs/architecture.md tells how to use it.
#pragma once

#include <afxwin.h>

#include <initializer_list>
#include <string>
#include <vector>

#include "gui/artwork.h"

namespace solidvnc::gui {

/** The colors of the windows. */
struct Palette {
    COLORREF band;        ///< The band at the top. It is always light, because it has the logo.
    COLORREF bandText;    ///< The text and the icons in the band.
    COLORREF background;  ///< The body of a window.
    COLORREF text;
    COLORREF icon;
    COLORREF link;
    COLORREF divider;
    COLORREF warning;
    HBRUSH backgroundBrush;
};

/** Get the colors. With high contrast, they are the colors that the user selected. */
Palette palette();

/** The fonts of a window. All of them come from the font for its text. */
struct Fonts {
    CFont text;
    CFont bold;
    CFont heading;  ///< For the titles of the sections.
    CFont link;     ///< With a line below the text.

    /**
     * Make the fonts.
     * @param base  The font for the text.
     */
    void create(const LOGFONT& base);
};

/** Get the font that the system uses for messages. */
LOGFONT messageFont();

/** The band at the top of a window. */
struct Band {
    int height = 0;    ///< In pixels. Zero shows no band.
    CString subtitle;  ///< The text after the logo.
};

/**
 * Paint the empty parts of a window: the band with the logo, and the body.
 * @param window  The window.
 * @param dc      The target.
 * @param band    The band.
 * @param fonts   The fonts.
 */
void paintBackground(CWnd& window, CDC& dc, const Band& band, Fonts& fonts);

/**
 * Get the space on the left side of the band that the logo uses.
 * @param bandHeight  The height of the band.
 */
int bandLogoWidth(int bandHeight);

/**
 * Gives a window class the shared appearance.
 *
 * Use it with CDialog, CFrameWnd or CWnd as the base class. Set the band
 * and make the fonts when the window starts. The window must have the style
 * WS_CLIPCHILDREN, then the controls in the band do not flicker.
 */
template <class Base>
class Styled : public Base {
public:
    using Base::Base;

protected:
    /** Paint the background, and give the controls its color. */
    LRESULT WindowProc(UINT message, WPARAM wParam, LPARAM lParam) override {
        switch (message) {
            case WM_ERASEBKGND:
                paintBackground(*this, *CDC::FromHandle(reinterpret_cast<HDC>(wParam)), band_, fonts_);
                return TRUE;
            case WM_CTLCOLORDLG:
            case WM_CTLCOLORBTN:
            case WM_CTLCOLORSTATIC: {
                const Palette colors = palette();
                const HDC dc = reinterpret_cast<HDC>(wParam);
                ::SetTextColor(dc, colors.text);
                ::SetBkColor(dc, colors.background);
                return reinterpret_cast<LRESULT>(colors.backgroundBrush);
            }
            default: return Base::WindowProc(message, wParam, lParam);
        }
    }

    Band band_;
    Fonts fonts_;
};

/** The base class of the dialogs. It uses the message font of the system. */
class StyledDialog : public Styled<CDialog> {
public:
    /**
     * Read the dialog resource.
     * @param resource  The number of the resource.
     * @param parent    The window below the dialog, or null.
     */
    StyledDialog(UINT resource, CWnd* parent);

protected:
    BOOL OnInitDialog() override;

    /**
     * Make a window that does not stop the other windows.
     * @param parent  The window below it.
     * @return False if there is no such window.
     */
    bool createModeless(CWnd* parent);

    /**
     * Show the band at the top.
     * @param height    The height, in dialog units.
     * @param subtitle  The text after the logo.
     */
    void showBand(int height, const CString& subtitle = CString());

    /**
     * Set the font of some controls.
     * @param font      The font.
     * @param controls  The numbers of the controls.
     */
    void setFont(CFont& font, std::initializer_list<int> controls);

    /**
     * Align the text of edit controls with the text above them.
     * @param controls  The numbers of the controls.
     */
    void removeMargins(std::initializer_list<int> controls);

private:
    std::vector<BYTE> template_;  ///< The resource with the message font.
};

/** Shows a line icon. Use it for a static control. */
class IconView : public CStatic {
public:
    /**
     * Connect the object to a control.
     * @param control  The number of the control.
     * @param parent   The dialog.
     * @param icon     The icon.
     * @param color    The color of the lines.
     */
    void attach(int control, CWnd* parent, Icon icon, COLORREF color = palette().icon);

protected:
    afx_msg void OnPaint();
    DECLARE_MESSAGE_MAP()

private:
    Icon icon_ = Icon::Info;
    COLORREF color_ = 0;
};

/** A thin line between two parts of a window. Use it for a static control. */
class Divider : public CStatic {
protected:
    afx_msg void OnPaint();
    DECLARE_MESSAGE_MAP()
};

/**
 * The base class of the buttons without a frame.
 *
 * The control must have the style BS_OWNERDRAW. The Return key and the space
 * bar push the button.
 */
class FlatButton : public CButton {
public:
    /**
     * Set the color below the button.
     * @param color  The color.
     */
    void setBackground(COLORREF color) { background_ = color; }

    void DrawItem(DRAWITEMSTRUCT* item) final;

protected:
    /**
     * Draw the contents.
     * @param dc    The target.
     * @param area  The area of the button.
     */
    virtual void paint(CDC& dc, const CRect& area) = 0;
    LRESULT WindowProc(UINT message, WPARAM wParam, LPARAM lParam) override;

    COLORREF background_ = palette().background;
};

/** A button that looks like a link. */
class LinkButton : public FlatButton {
public:
    /**
     * Make the button as wide as its text, but not wider than now.
     * Set the font and the text before this call.
     */
    void fitToText();

protected:
    void paint(CDC& dc, const CRect& area) override;
};

/** A button with only an icon. Its window text is for screen readers. */
class IconButton : public FlatButton {
public:
    /**
     * Select the icon.
     * @param icon   The icon.
     * @param color  The color of the lines.
     */
    void setIcon(Icon icon, COLORREF color) {
        icon_ = icon;
        color_ = color;
    }

protected:
    void paint(CDC& dc, const CRect& area) override;

private:
    Icon icon_ = Icon::Menu;
    COLORREF color_ = 0;
};

}  // namespace solidvnc::gui
