// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include <cstdio>
#include <exception>

#include "cli/actions.h"
#include "cli/console.h"
#include "cli/console_viewer.h"
#include "solidvnc/base/files.h"
#include "viewer/locked_settings.h"
#include "viewer/server_address.h"

using namespace solidvnc;
using namespace solidvnc::viewer;

namespace {

/** Write the help text. */
void printHelp() {
    std::printf(
        "usage: solidvnc-cli [options] COMPUTER\n"
        "COMPUTER is HOST, HOST:DISPLAY, HOST::PORT, a .solidvnc file or the name\n"
        "of a saved computer.\n"
        "For Windows Remote Desktop, it is rdp://HOST or rdp://HOST::PORT.\n"
        "For a Citrix server, it is ica://HOST or ica://HOST::PORT.\n"
        "It can also be a code for the gateway, for example 123-456-789.\n"
        "\n"
        "Steps. The program does them in the sequence that you give:\n"
        "%s"
        "\n"
        "Settings of the connection:\n"
        "%s"
        "\n"
        "Other options:\n"
        "%s%s%s%s%s%s%s"
        "\n"
        "The user name and the password come from the environment variables\n"
        "VNC_USERNAME and VNC_PASSWORD, or the program asks for them. The access\n"
        "key of the gateway comes from SOLIDVNC_GATEWAY_KEY, or from the settings.\n",
        ConsoleCommandLine::actionHelp().c_str(), CommandLine::optionHelp().c_str(),
        CommandLine::helpLine("timeout", " SECONDS", "The maximum time to wait for the server").c_str(),
        CommandLine::helpLine("accept-new", "", "Accept a new computer without a question").c_str(),
        CommandLine::helpLine("save-files", " DIR", "Save the files from the other computer here").c_str(),
        CommandLine::helpLine("gateway", " ADDRESS", "The gateway that finds a computer with a code").c_str(),
        CommandLine::helpLine("policy-files", " DIR", "Make the files for the Group Policy editor of Windows").c_str(),
        CommandLine::helpLine("help", "", "Show this text").c_str(),
        CommandLine::helpLine("version", "", "Show the version").c_str());
}

/**
 * Make the files that the Group Policy editor of Windows needs.
 * @param directory  The directory. The text goes into its directory "en-US", as in Windows.
 * @throws std::runtime_error  The program cannot write the files.
 */
void writePolicyFiles(const std::string& directory) {
    const policy::Template files = makePolicyTemplate();
    writeFile(joinPath(directory, "SolidVNC-Client.admx"), files.admx);
    const std::string texts = joinPath(directory, "en-US");
    makeDirectory(texts);
    writeFile(joinPath(texts, "SolidVNC-Client.adml"), files.adml);
}

/**
 * Operate the program.
 * @param arguments  The arguments without the program name.
 * @return The exit code.
 */
int run(const std::vector<std::string>& arguments) {
    ComputerList computers(savedComputersPath());
    try {
        computers.reload();
    } catch (const std::exception& error) {
        // The user can still connect to an address.
        std::fprintf(stderr, "solidvnc-cli: %s\n", error.what());
    }
    const SettingsStore store(settingsDirectory(), LockedSettings::ofThisComputer());
    ConsoleCommandLine commandLine(store.defaults(), &computers);
    commandLine.parse(arguments);
    if (commandLine.versionWanted()) {
        std::puts("SolidVNC " SOLIDVNC_VERSION);
        return 0;
    }
    if (!commandLine.policyFiles().empty()) {
        writePolicyFiles(commandLine.policyFiles());
        return 0;
    }
    if (commandLine.helpWanted() || commandLine.connection().address.empty()) {
        printHelp();
        return commandLine.helpWanted() ? 0 : 2;
    }
    prepareRandomNumbers();
    // The administrator has priority over the command line, the saved computers and the files.
    SavedConnection target = commandLine.connection();
    GatewaySettings gateway = commandLine.gateway(store.gateway());
    store.locked().apply(target.options);
    store.locked().apply(gateway);
    ConsoleViewer viewer(target, ServerTrust(knownServersPath()), commandLine.timeout(), commandLine.acceptNew(),
                         commandLine.saveFiles(), std::move(gateway));
    if (target.wake) viewer.waitForStart();
    // The server accepts input only after its first picture.
    viewer.waitForPicture();
    for (const auto& action : commandLine.actions()) action->run(viewer);
    viewer.close();
    return 0;
}

}  // namespace

/**
 * Start the program.
 * @param count   The number of arguments.
 * @param values  The arguments.
 * @return 0 if all steps are done, 1 after a failure, or 2 after a wrong command line.
 */
int main(int count, char** values) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        return run(consoleArguments(count, values));
    } catch (const std::invalid_argument& error) {
        std::fprintf(stderr, "solidvnc-cli: %s\n", error.what());
        return 2;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "solidvnc-cli: %s\n", error.what());
        return 1;
    }
}
