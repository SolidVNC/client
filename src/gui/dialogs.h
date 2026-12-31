// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <afxwin.h>
#include <afxdlgs.h>

#include "gui/resource.h"
#include "solidvnc/base/session.h"
#include "viewer/connection_file.h"
#include "viewer/server_trust.h"

namespace solidvnc::gui {

/** Asks for the user name and the password. */
class PasswordDialog : public CDialog {
public:
    /**
     * Make the dialog.
     * @param request  The data that the server wants.
     * @param parent   The window below the dialog.
     */
    PasswordDialog(const CredentialRequest& request, CWnd* parent)
        : CDialog(IDD_PASSWORD, parent), request_(request) {}

    /** Get the answer of the user. The dialog does not keep it. */
    Credentials takeCredentials() { return std::move(credentials_); }

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;

private:
    CredentialRequest request_;
    Credentials credentials_;
};

/** Asks if the server is the correct computer. */
class IdentityDialog : public CDialog {
public:
    /**
     * Make the dialog.
     * @param question  The reason for the dialog.
     * @param identity  The identity of the server.
     * @param computer  The address that the user gave.
     * @param parent    The window below the dialog.
     */
    IdentityDialog(viewer::TrustQuestion question, ServerIdentity identity, std::string computer,
                   CWnd* parent)
        : CDialog(IDD_IDENTITY, parent), question_(question), identity_(std::move(identity)),
          computer_(std::move(computer)) {}

protected:
    BOOL OnInitDialog() override;

private:
    viewer::TrustQuestion question_;
    ServerIdentity identity_;
    std::string computer_;
};

/** Shows the version and the license. */
class AboutDialog : public CDialog {
public:
    /**
     * Make the dialog.
     * @param parent  The window below the dialog.
     */
    explicit AboutDialog(CWnd* parent) : CDialog(IDD_ABOUT, parent) {}

protected:
    BOOL OnInitDialog() override;
};

/** The base class of the pages in the options window. */
class OptionsPage : public CPropertyPage {
public:
    /**
     * Make a page.
     * @param page     The number of the dialog resource.
     * @param options  The settings that the page shows and changes.
     */
    OptionsPage(UINT page, viewer::ViewerOptions& options) : CPropertyPage(page), options_(options) {}

protected:
    /**
     * Exchange a check box and a setting.
     * @param exchange  The MFC data exchange.
     * @param control   The number of the check box.
     * @param value     The setting.
     */
    static void exchangeCheck(CDataExchange* exchange, int control, bool& value);

    viewer::ViewerOptions& options_;
};

/** The settings for the size of the picture. */
class DisplayPage : public OptionsPage {
public:
    explicit DisplayPage(viewer::ViewerOptions& options) : OptionsPage(IDD_DISPLAY_PAGE, options) {}

protected:
    void DoDataExchange(CDataExchange* exchange) override;
};

/** The settings for the connection. */
class ConnectionPage : public OptionsPage {
public:
    /**
     * Make the page.
     * @param options  The settings.
     * @param store    Has the list of the last computers.
     */
    ConnectionPage(viewer::ViewerOptions& options, viewer::SettingsStore& store)
        : OptionsPage(IDD_CONNECTION_PAGE, options), store_(store) {}

protected:
    BOOL OnInitDialog() override;
    void DoDataExchange(CDataExchange* exchange) override;
    afx_msg void OnClearRecent();
    DECLARE_MESSAGE_MAP()

private:
    viewer::SettingsStore& store_;
};

/**
 * Show the options window.
 * @param options  The settings. They change only if the user pushes OK.
 * @param store    Has the list of the last computers.
 * @param parent   The window below the options window.
 * @return True if the user pushed OK.
 */
bool showOptions(viewer::ViewerOptions& options, viewer::SettingsStore& store, CWnd* parent);

/** The start window. It asks for a computer. */
class LauncherDialog : public CDialog {
public:
    /**
     * Make the window.
     * @param store    The settings of the user.
     * @param initial  The address and the settings to start with.
     */
    LauncherDialog(viewer::SettingsStore& store, viewer::SavedConnection initial)
        : CDialog(IDD_LAUNCHER), store_(store), connection_(std::move(initial)) {}

    /** Get the computer that the user selected. */
    const viewer::SavedConnection& connection() const noexcept { return connection_; }

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    afx_msg void OnOptions();
    afx_msg void OnOpenFile();
    afx_msg void OnAbout();
    DECLARE_MESSAGE_MAP()

private:
    /** Show the last computers in the list. */
    void fillAddresses();

    viewer::SettingsStore& store_;
    viewer::SavedConnection connection_;
};

}  // namespace solidvnc::gui
