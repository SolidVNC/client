// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <string>

#include "gui/style.h"

namespace solidvnc::gui {

/**
 * The base class of a window that stays open beside the remote screen.
 *
 * The user can operate the remote screen while it is open. Close only hides
 * it, thus its contents stay until the connection ends.
 */
class SideWindow : public StyledDialog {
public:
    /**
     * Make the object. The first call of open() or openQuietly() makes the window.
     * @param resource  The number of the dialog resource.
     * @param parent    The window below this window.
     * @param title     The first part of the title.
     */
    SideWindow(UINT resource, CWnd* parent, const TCHAR* title);

    /**
     * Show the window, and give it the keyboard.
     * @param computer  The name of the other computer, for the title.
     */
    void open(const std::string& computer);

    /**
     * Show the window without the keyboard. Thus the user can continue to
     * type on the remote screen.
     * @param computer  The name of the other computer, for the title.
     */
    void openQuietly(const std::string& computer);

protected:
    /**
     * Start the window. Derived classes call this function first.
     * @return FALSE, because openQuietly() must not take the keyboard.
     */
    BOOL OnInitDialog() override;
    void OnCancel() override;

    /** Let the controls show the data. The window exists. */
    virtual void update() = 0;

    /** Get the number of the control that gets the keyboard in open(). */
    virtual int firstControl() const = 0;

private:
    /**
     * Make the window, if there is none.
     * @param computer  The name of the other computer.
     */
    void create(const std::string& computer);

    CWnd* parent_;
    const TCHAR* title_;
};

}  // namespace solidvnc::gui
