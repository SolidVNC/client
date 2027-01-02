// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <afxwin.h>

#include <memory>
#include <string>
#include <vector>

#include "viewer/command_line.h"

namespace solidvnc::gui {

/**
 * The base class of the programs that connect to a computer.
 *
 * It reads the settings, the saved computers and the command line. A derived
 * class supplies the start window.
 */
class ViewerApp : public CWinApp {
public:
    BOOL InitInstance() override;

    /**
     * Connect to a computer as the command line does, and show the result to
     * the user. The function returns when the connection ends.
     * @param arguments  The arguments, for example the name of a saved computer.
     */
    void connectTo(const std::vector<std::string>& arguments);

protected:
    /**
     * Get the name of the program file, for the help text.
     * @return The name, for example "solidvnc".
     */
    virtual const char* programName() const = 0;

    /**
     * Do the work of the program. The program ends when this function returns.
     * @param target  The computer from the command line. The address is empty if there is none.
     */
    virtual void runWindows(viewer::SavedConnection target) = 0;

    /**
     * Connect to a computer, and show the result to the user. The function
     * returns when the connection ends.
     * @param target  The computer and the settings.
     * @return True if the connection ended without a failure.
     */
    bool connect(const viewer::SavedConnection& target);

    /** Get the settings of the user. */
    viewer::SettingsStore& store() noexcept { return *store_; }

    /** Get the saved computers of the user. */
    viewer::ComputerList& computers() noexcept { return *computers_; }

private:
    /**
     * Ask the user about a link, and then connect.
     * @param link  The link. It can come from any web page.
     */
    void openLink(const std::string& link);

    /**
     * Read the command line.
     * @param commandLine  Receives the result.
     * @param arguments    The arguments of the program.
     * @return False if the program must stop.
     */
    bool readCommandLine(viewer::CommandLine& commandLine, const std::vector<std::string>& arguments) const;

    std::unique_ptr<viewer::SettingsStore> store_;
    std::unique_ptr<viewer::ComputerList> computers_;
};

/**
 * Read the list of saved computers again, if it changed. If the file is
 * damaged, tell the user.
 * @param computers  The list.
 * @return True if the list changed.
 */
bool reloadComputers(viewer::ComputerList& computers);

}  // namespace solidvnc::gui
