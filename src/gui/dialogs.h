// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <afxwin.h>
#include <afxcmn.h>
#include <afxdlgs.h>

#include <array>
#include <cstdint>
#include <optional>

#include "gui/resource.h"
#include "gui/style.h"
#include "gui/system_links.h"
#include "solidvnc/base/session.h"
#include "viewer/computer_list.h"
#include "viewer/connection_file.h"
#include "viewer/gateway.h"
#include "viewer/server_trust.h"

namespace solidvnc::gui {

/**
 * Get a sentence about the safety of a connection.
 * @param security  The security method.
 */
CString securityText(const SecurityInfo& security);

/**
 * Get the title for securityText().
 * @param security  The security method.
 */
const TCHAR* securityTitle(const SecurityInfo& security);

/**
 * Get the color for the icon of a connection.
 * @param security  The security method.
 */
COLORREF securityColor(const SecurityInfo& security);

/**
 * Collects random numbers for the encryption from the mouse and the keyboard.
 * Refer to solidvnc/tls/random.h.
 */
class RandomDialog : public StyledDialog {
public:
    /**
     * Make the dialog.
     * @param parent  The window below the dialog.
     */
    explicit RandomDialog(CWnd* parent) : StyledDialog(IDD_RANDOM, parent) {}

protected:
    BOOL OnInitDialog() override;
    BOOL PreTranslateMessage(MSG* message) override;

private:
    /**
     * Use an event, and show the progress. Close the dialog when it has all numbers.
     * @param value  The key, or the position of the mouse.
     */
    void add(std::uint32_t value);

    /**
     * Use the position of the mouse when it is not above the dialog. The
     * system sends no messages for these movements.
     */
    void addOutsidePosition();

    IconView icon_;
    CPoint outside_;
};

/** Asks if the server is the correct computer. */
class IdentityDialog : public StyledDialog {
public:
    /**
     * Make the dialog.
     * @param question  The reason for the dialog.
     * @param identity  The identity of the server.
     * @param computer  The address that the user gave.
     * @param gateway   True if this is the address of the gateway.
     * @param parent    The window below the dialog.
     */
    IdentityDialog(viewer::TrustQuestion question, ServerIdentity identity, std::string computer,
                   bool gateway, CWnd* parent)
        : StyledDialog(IDD_IDENTITY, parent), question_(question), identity_(std::move(identity)),
          computer_(std::move(computer)), gateway_(gateway) {}

protected:
    BOOL OnInitDialog() override;

private:
    viewer::TrustQuestion question_;
    ServerIdentity identity_;
    std::string computer_;
    bool gateway_;
    IconView icon_;
};

/** The data for the connection information window. */
struct ConnectionInformation {
    std::string name;
    std::string address;
    Size screen;
    SecurityInfo security;
    ServerIdentity identity;  ///< It is empty if the server has none.
    std::optional<p2p::DirectPath> path;  ///< Only if the gateway found the computer.
};

/** Shows the computer and the safety of a connection. */
class InformationDialog : public StyledDialog {
public:
    /**
     * Make the dialog.
     * @param information  The data.
     * @param parent       The window below the dialog.
     */
    InformationDialog(ConnectionInformation information, CWnd* parent)
        : StyledDialog(IDD_INFORMATION, parent), information_(std::move(information)) {}

protected:
    BOOL OnInitDialog() override;

private:
    ConnectionInformation information_;
    Divider divider_;
    std::array<IconView, 3> icons_;
};

/** Shows the version and the license. */
class AboutDialog : public StyledDialog {
public:
    /**
     * Make the dialog.
     * @param parent  The window below the dialog.
     */
    explicit AboutDialog(CWnd* parent) : StyledDialog(IDD_ABOUT, parent) {}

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
     * @param locked   The settings that the user cannot change.
     */
    OptionsPage(UINT page, viewer::ViewerOptions& options, const viewer::LockedSettings& locked)
        : CPropertyPage(page), options_(options), locked_(locked) {}

protected:
    /**
     * Exchange a check box and a setting.
     * @param exchange  The MFC data exchange.
     * @param control   The number of the check box.
     * @param value     The setting.
     */
    static void exchangeCheck(CDataExchange* exchange, int control, bool& value);

    viewer::ViewerOptions& options_;
    const viewer::LockedSettings& locked_;
};

/** The settings for the size of the picture. */
class DisplayPage : public OptionsPage {
public:
    /**
     * Make the page.
     * @param options  The settings.
     * @param locked   The settings that the user cannot change.
     */
    DisplayPage(viewer::ViewerOptions& options, const viewer::LockedSettings& locked)
        : OptionsPage(IDD_DISPLAY_PAGE, options, locked) {}

protected:
    BOOL OnInitDialog() override;
    void DoDataExchange(CDataExchange* exchange) override;
};

/** The settings for the connection. */
class ConnectionPage : public OptionsPage {
public:
    /**
     * Make the page.
     * @param options  The settings.
     * @param locked   The settings that the user cannot change.
     * @param store    Has the list of the last computers. If it is null, the page does not show
     *     the button for this list.
     */
    ConnectionPage(viewer::ViewerOptions& options, const viewer::LockedSettings& locked, viewer::SettingsStore* store)
        : OptionsPage(IDD_CONNECTION_PAGE, options, locked), store_(store) {}

    /** Select the program for links, if the user changed it. Call this after the user pushed OK. */
    void applyLinks() const;

protected:
    BOOL OnInitDialog() override;
    void DoDataExchange(CDataExchange* exchange) override;
    afx_msg void OnClearRecent();
    DECLARE_MESSAGE_MAP()

private:
    viewer::SettingsStore* store_;
    std::optional<bool> systemLinks_ = opensLinks();  ///< The system has the same setting.
    bool links_ = systemLinks_.value_or(false);       ///< The selection of the user.
};

/** The gateway for the computers with a code. */
class GatewayPage : public CPropertyPage {
public:
    /**
     * Make the page.
     * @param settings  The gateway that the page shows and changes.
     * @param locked    The settings that the user cannot change.
     */
    GatewayPage(viewer::GatewaySettings& settings, const viewer::LockedSettings& locked)
        : CPropertyPage(IDD_GATEWAY_PAGE), settings_(settings), locked_(locked) {}

protected:
    BOOL OnInitDialog() override;
    void DoDataExchange(CDataExchange* exchange) override;

private:
    viewer::GatewaySettings& settings_;
    const viewer::LockedSettings& locked_;
};

/**
 * Ask the user for the gateway, if there is none.
 * @param store   Has the gateway, and keeps the new one.
 * @param parent  The window below the new window.
 * @return True if there is a gateway now.
 */
bool needGateway(viewer::SettingsStore& store, CWnd* parent);

/**
 * Show the options window.
 * @param options  The settings. They change only if the user pushes OK.
 * @param store    Has the list of the last computers and the gateway. It keeps the changes of these.
 * @param parent   The window below the options window.
 * @return True if the user pushed OK.
 */
bool showOptions(viewer::ViewerOptions& options, viewer::SettingsStore& store, CWnd* parent);

/** The start window. It asks for a computer. */
class LauncherDialog : public StyledDialog {
public:
    /**
     * Make the window.
     * @param store      The settings of the user.
     * @param computers  The saved computers.
     * @param initial    The computer to start with.
     */
    LauncherDialog(viewer::SettingsStore& store, viewer::ComputerList& computers, viewer::SavedConnection initial);

    /** Get the computer that the user selected. */
    const viewer::SavedConnection& connection() const noexcept { return connection_; }

protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    afx_msg void OnOptions();
    afx_msg void OnSave();
    afx_msg void OnOpenFile();
    afx_msg void OnAbout();
    afx_msg void OnRecent(UINT control);
    BOOL PreTranslateMessage(MSG* message) override;
    DECLARE_MESSAGE_MAP()

private:
    /** Show the last computers in the list and as links. The list also has the saved computers. */
    void fillAddresses();

    /**
     * Get the computer for a text.
     * @param text  The name of a saved computer, or an address.
     * @return The saved computer, or the address with the options of this window.
     */
    viewer::SavedConnection computerFor(const std::string& text) const;

    viewer::SettingsStore& store_;
    viewer::ComputerList& computers_;
    viewer::SavedConnection connection_;
    viewer::ViewerOptions defaults_;  ///< The options for a computer that is not in the list.
    std::array<IconView, 2> icons_;
    Divider divider_;
    std::array<LinkButton, IDC_RECENT_LAST - IDC_RECENT_FIRST + 1> recent_;
    std::array<CRect, IDC_RECENT_LAST - IDC_RECENT_FIRST + 1> recentAreas_;  ///< The full space for each link.
    LinkButton openFile_;
    IconButton options_;
    IconButton about_;
    CToolTipCtrl tips_;  ///< The names of the buttons that have only an icon.
};

}  // namespace solidvnc::gui
