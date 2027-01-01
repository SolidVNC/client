// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <afxwin.h>

#include <functional>
#include <string>

#include "gui/style.h"
#include "viewer/chat_log.h"

namespace solidvnc::gui {

/**
 * The window to write to the person at the other computer.
 *
 * The user can operate the remote screen while it is open. Close only hides
 * it, thus the messages stay until the connection ends.
 */
class ChatWindow : public StyledDialog {
public:
    /** Sends a message. The parameter is the UTF-8 text. */
    using Send = std::function<void(const std::string& text)>;

    /**
     * Make the object. The first call of open() or add() makes the window.
     * @param parent  The window below this window.
     * @param send    The function that sends a message.
     */
    ChatWindow(CWnd* parent, Send send);

    /**
     * Permit or stop new messages.
     * @param on  True if the other computer can get messages.
     */
    void setAvailable(bool on);

    /**
     * Show the window, and give it the keyboard.
     * @param computer  The name of the other computer, for the title.
     */
    void open(const std::string& computer);

    /**
     * Show a message. The window opens, but it does not get the keyboard.
     * Thus the user can continue to type on the remote screen.
     * @param computer  The name of the other computer, for the title.
     * @param who       The person who wrote the message.
     * @param text      The UTF-8 text.
     */
    void add(const std::string& computer, const std::string& who, const std::string& text);

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void OnCancel() override;

private:
    /**
     * Make the window, if there is none.
     * @param computer  The name of the other computer.
     */
    void create(const std::string& computer);

    /** Let the controls agree with available_. */
    void updateControls();

    /** Show all messages, with the last one at the bottom. */
    void showMessages();

    CWnd* parent_;
    Send send_;
    viewer::ChatLog log_;
    bool available_ = false;
};

}  // namespace solidvnc::gui
