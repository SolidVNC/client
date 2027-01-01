// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <functional>
#include <string>

#include "gui/side_window.h"
#include "viewer/chat_log.h"

namespace solidvnc::gui {

/** The window to write to the person at the other computer. */
class ChatWindow : public SideWindow {
public:
    /** Sends a message. The parameter is the UTF-8 text. */
    using Send = std::function<void(const std::string& text)>;

    /**
     * Make the object.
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
     * Show a message. The window opens without the keyboard.
     * @param computer  The name of the other computer, for the title.
     * @param who       The person who wrote the message.
     * @param text      The UTF-8 text.
     */
    void add(const std::string& computer, const std::string& who, const std::string& text);

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    void update() override;
    int firstControl() const override;

private:
    Send send_;
    viewer::ChatLog log_;
    bool available_ = false;
};

}  // namespace solidvnc::gui
