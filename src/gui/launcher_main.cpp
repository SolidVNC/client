// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The quick launcher. It asks for a computer, or gets it from the command
// line. Then it opens the viewer window.
#include <afxwin.h>
#include <afxcmn.h>
#include <shellapi.h>

#include "gui/dialogs.h"
#include "gui/text.h"
#include "gui/viewer_frame.h"
#include "viewer/command_line.h"
#include "viewer/files.h"

namespace solidvnc::gui {

namespace {

/** Get the arguments of the program as UTF-8 text, without the program name. */
std::vector<std::string> programArguments() {
    std::vector<std::string> result;
#ifdef UNICODE
    int count = 0;
    LPWSTR* values = CommandLineToArgvW(GetCommandLineW(), &count);
    for (int i = 1; i < count; ++i) result.push_back(viewer::wideToUtf8(values[i]));
    LocalFree(values);
#else
    // Windows 95 does not have CommandLineToArgvW().
    for (int i = 1; i < __argc; ++i) result.push_back(fromCString(CString(__argv[i])));
#endif
    return result;
}

}  // namespace

/** The program. */
class LauncherApp : public CWinApp {
public:
    BOOL InitInstance() override;

private:
    /**
     * Read the command line.
     * @param commandLine  Receives the result.
     * @return False if the program must stop.
     */
    static bool readCommandLine(viewer::CommandLine& commandLine);

    /**
     * Connect to a computer, and show the result to the user.
     * @param target  The computer and the settings.
     * @param store   Receives the address after a good connection.
     * @return True if the connection ended without a failure.
     */
    static bool connect(const viewer::SavedConnection& target, viewer::SettingsStore& store);
};

BOOL LauncherApp::InitInstance() {
    CWinApp::InitInstance();
    INITCOMMONCONTROLSEX controls{sizeof controls, ICC_WIN95_CLASSES};
    InitCommonControlsEx(&controls);

    viewer::SettingsStore store(viewer::settingsDirectory());
    viewer::CommandLine commandLine(store.defaults());
    if (!readCommandLine(commandLine)) return FALSE;
    viewer::SavedConnection target = commandLine.connection();

    // With an address, connect immediately. After a failure, show the
    // launcher with the address, so that the user can correct it.
    if (!target.address.empty() && connect(target, store)) return FALSE;
    while (true) {
        LauncherDialog dialog(store, target);
        if (dialog.DoModal() != IDOK) break;
        target = dialog.connection();
        if (connect(target, store)) break;
    }
    return FALSE;  // The work is complete, thus do not start the message loop.
}

bool LauncherApp::readCommandLine(viewer::CommandLine& commandLine) {
    try {
        commandLine.parse(programArguments());
    } catch (const viewer::OptionError& error) {
        AfxMessageBox(toCString(error.what()));
        return false;
    }
    if (commandLine.versionWanted()) {
        AboutDialog(nullptr).DoModal();
        return false;
    }
    if (commandLine.helpWanted()) {
        AfxMessageBox(toCString("usage: solidvnc [options] [COMPUTER]\n\n" + viewer::CommandLine::optionHelp()),
                      MB_OK | MB_ICONINFORMATION);
        return false;
    }
    return true;
}

bool LauncherApp::connect(const viewer::SavedConnection& target, viewer::SettingsStore& store) {
    try {
        ViewerFrame frame(target);
        const SessionResult result = frame.run();
        if (result.reason == EndReason::Stopped) {
            store.addRecent(target.address);
            return true;
        }
        AfxMessageBox(toCString(result.message));
    } catch (const std::exception& error) {
        AfxMessageBox(toCString(error.what()));
    }
    return false;
}

}  // namespace solidvnc::gui

solidvnc::gui::LauncherApp theApp;
