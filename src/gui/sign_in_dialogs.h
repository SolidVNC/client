// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The windows for the sign-in: the password, the web page of an account
// service, and the questions of the server.
#pragma once

#include <afxwin.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "gui/resource.h"
#include "gui/style.h"
#include "solidvnc/base/session.h"

namespace solidvnc::gui {

/** The base class of the dialogs that change their rows at the start. */
class RowDialog : public StyledDialog {
protected:
    using StyledDialog::StyledDialog;

    /**
     * Get the position of a control in the dialog.
     * @param control  The number of the control.
     */
    CRect areaOf(int control) const;

    /**
     * Move controls down, and make the window higher.
     * @param controls  The numbers of the controls.
     * @param space     The distance in pixels. A negative number moves them up.
     */
    void moveDown(std::initializer_list<int> controls, int space);

    /**
     * Change dialog units to pixels.
     * @param area  The area in dialog units.
     */
    CRect pixels(CRect area) const;
};

/** Asks for the user name and the password, or for an account service. */
class PasswordDialog : public RowDialog {
public:
    /**
     * Make the dialog.
     * @param request  The data that the server wants.
     * @param parent   The window below the dialog.
     */
    PasswordDialog(const CredentialRequest& request, CWnd* parent)
        : RowDialog(IDD_PASSWORD, parent), request_(request) {}

    /** Get the account service that the user selected, or nothing for a password. */
    const std::optional<TokenMethod>& service() const noexcept { return service_; }

    /** Get the answer of the user. The dialog does not keep it. */
    Credentials takeCredentials() { return std::move(credentials_); }

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    afx_msg void OnService(UINT control);
    DECLARE_MESSAGE_MAP()

private:
    /** Add a button for each account service above the user name. */
    void addServices();

    CredentialRequest request_;
    IconView icon_;
    std::vector<std::unique_ptr<CButton>> buttons_;
    std::optional<TokenMethod> service_;
    Credentials credentials_;
};

/** Opens the web page of an account service, and waits. The frame window closes the dialog at the end. */
class BrowserDialog : public StyledDialog {
public:
    /**
     * Make the dialog.
     * @param address  The address of the web page.
     * @param service  The name of the account service.
     * @param parent   The window below the dialog.
     */
    BrowserDialog(std::string address, std::string service, CWnd* parent)
        : StyledDialog(IDD_BROWSER, parent), address_(std::move(address)), service_(std::move(service)) {}

protected:
    BOOL OnInitDialog() override;
    void OnOK() override {}  // Only the frame window knows the end of the sign-in.
    afx_msg void OnOpenPage();
    afx_msg void OnCopyAddress();
    DECLARE_MESSAGE_MAP()

private:
    const std::string address_;
    const std::string service_;
    IconView icon_;
    LinkButton openPage_;
    LinkButton copyAddress_;
};

/** Shows the questions of the server, and gets the answers. */
class QuestionsDialog : public RowDialog {
public:
    /**
     * Make the dialog.
     * @param request   The questions.
     * @param computer  The name of the server for the user.
     * @param parent    The window below the dialog.
     */
    QuestionsDialog(const SignInQuestions& request, std::string computer, CWnd* parent)
        : RowDialog(IDD_QUESTIONS, parent), request_(request), computer_(std::move(computer)) {}

    /** Get the answers of the user. The dialog does not keep them. */
    std::vector<std::string> takeAnswers() { return std::move(answers_); }

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;

private:
    /**
     * Add a text of the server. A long text gets a scroll bar.
     * @param text  The text.
     * @param area  The position and the width. The function sets the height.
     */
    void addText(const std::string& text, CRect& area);

    const SignInQuestions request_;
    const std::string computer_;
    IconView icon_;
    std::vector<std::unique_ptr<CEdit>> texts_;
    std::vector<std::unique_ptr<CEdit>> fields_;
    std::vector<std::string> answers_;
};

}  // namespace solidvnc::gui
