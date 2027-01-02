// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/viewer_app.h"

#include <afxcmn.h>
#include <shellapi.h>

#include <thread>

#include "gui/dialogs.h"
#include "gui/system_links.h"
#include "gui/text.h"
#include "gui/viewer_frame.h"
#include "solidvnc/base/files.h"
#include "solidvnc/base/tcp_stream.h"
#include "solidvnc/tls/random.h"
#include "viewer/gateway.h"
#include "viewer/server_link.h"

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

/**
 * Do not load libraries from the current directory. When the user opens a
 * connection file, that is the directory of the file, for example Downloads.
 */
void protectLibraries() {
#ifdef _WIN32
    using SetDirectory = BOOL(WINAPI*)(LPCSTR);
    // Windows XP is the first version that has the function.
    const auto function = reinterpret_cast<SetDirectory>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandle(_T("kernel32.dll")), "SetDllDirectoryA")));
    if (function != nullptr) function("");
#endif
}

}  // namespace

BOOL ViewerApp::InitInstance() {
    protectLibraries();
    CWinApp::InitInstance();
    INITCOMMONCONTROLSEX controls{sizeof controls, ICC_WIN95_CLASSES};
    InitCommonControlsEx(&controls);
#ifdef __MSDOS__
    // DOS needs some seconds to get a network address. Start before the user types.
    std::thread(TcpStream::prepare).detach();
#endif

    try {
        store_ = std::make_unique<viewer::SettingsStore>(settingsDirectory(), viewer::LockedSettings::ofThisComputer());
    } catch (const policy::PolicyError& error) {
        AfxMessageBox(toCString(error.what()));
        return FALSE;
    }
    computers_ = std::make_unique<viewer::ComputerList>(viewer::savedComputersPath());
    reloadComputers(*computers_);
    std::vector<std::string> arguments = programArguments();
    try {
        if (arguments.empty()) {
            GetSystemMetrics(SM_CXSCREEN);  // This starts the connection to the window system.
            arguments = receiveArguments([] {
                MSG message;
                PeekMessage(&message, nullptr, 0, 0, PM_NOREMOVE);
            });
        }
        if (const auto link = viewer::linkFromArguments(arguments)) {
            openLink(*link);
            return FALSE;
        }
    } catch (const std::invalid_argument& error) {
        AfxMessageBox(toCString(error.what()));
        return FALSE;
    }
    viewer::CommandLine commandLine(store_->defaults(), computers_.get());
    if (readCommandLine(commandLine, arguments)) runWindows(commandLine.connection());
    return FALSE;  // The work is complete, thus do not start the message loop.
}

void ViewerApp::openLink(const std::string& link) {
    const std::string address = viewer::formatServerAddress(viewer::parseLink(link));
    const CString question = toCString("A link wants to connect to this computer:\n\n" + address +
                                       "\n\nDo you want to connect? Push No if you did not expect this.");
    if (AfxMessageBox(question, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return;
    runWindows({address, store_->defaults()});
}

bool ViewerApp::readCommandLine(viewer::CommandLine& commandLine,
                                const std::vector<std::string>& arguments) const {
    try {
        commandLine.parse(arguments);
    } catch (const viewer::OptionError& error) {
        AfxMessageBox(toCString(error.what()));
        return false;
    }
    if (commandLine.versionWanted()) {
        AboutDialog(nullptr).DoModal();
        return false;
    }
    if (commandLine.helpWanted()) {
        AfxMessageBox(toCString("usage: " + std::string(programName()) + " [options] [COMPUTER]\n\n" +
                                viewer::CommandLine::optionHelp()),
                      MB_OK | MB_ICONINFORMATION);
        return false;
    }
    return true;
}

void ViewerApp::connectTo(const std::vector<std::string>& arguments) {
    viewer::CommandLine commandLine(store_->defaults(), computers_.get());
    try {
        commandLine.parse(arguments);
    } catch (const viewer::OptionError& error) {
        AfxMessageBox(toCString(error.what()));
        return;
    }
    connect(commandLine.connection());
}

bool ViewerApp::connect(const viewer::SavedConnection& target) {
    if (!tls::randomReady() && RandomDialog(nullptr).DoModal() != IDOK) return false;
    try {
        const auto server = target.recording ? viewer::ServerAddress{} : viewer::parseServerAddress(target.address);
        if (server.protocol == viewer::Protocol::Code && !needGateway(*store_, nullptr)) return false;
        // All connections of the windows come here, thus no file and no option can go around the administrator.
        viewer::SavedConnection permitted = target;
        store_->locked().apply(permitted.options);
        while (true) {
            ViewerFrame frame(permitted, *store_);
            const SessionResult result = frame.run();
            if (result.reason == EndReason::Stopped) {
                // A one-time code is not good for a second connection.
                if (!viewer::hasOneTimeCode(server)) store_->addRecent(target.label());
                return true;
            }
            if (!frame.canWake()) {
                AfxMessageBox(toCString(result.message));
                return false;
            }
            const CString question = toCString(result.message + "\n\nThe computer can be off, or it sleeps. "
                                                                "Do you want to start it over the network?");
            if (AfxMessageBox(question, MB_YESNO | MB_ICONQUESTION) != IDYES) return false;
            permitted.wake = true;
        }
    } catch (const std::exception& error) {
        AfxMessageBox(toCString(error.what()));
    }
    return false;
}

bool reloadComputers(viewer::ComputerList& computers) {
    try {
        return computers.reload();
    } catch (const std::exception& error) {
        AfxMessageBox(toCString(error.what()));
        return false;
    }
}

}  // namespace solidvnc::gui
