// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "gui/process.h"

#include "gui/text.h"
#include "viewer/command_line.h"

namespace solidvnc::gui {

bool startProgram(const std::vector<std::string>& arguments) {
    TCHAR program[1024] = {};
    GetModuleFileName(nullptr, program, static_cast<DWORD>(std::size(program) - 1));
    std::string text = viewer::quoteArgument(fromCString(program));
    for (const std::string& argument : arguments) text += " " + viewer::quoteArgument(argument);
    CString line = toCString(text);
    STARTUPINFO start{};
    start.cb = sizeof start;
    PROCESS_INFORMATION process{};
    const BOOL good =
        CreateProcess(program, line.GetBuffer(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &process);
    line.ReleaseBuffer();
    if (!good) return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

}  // namespace solidvnc::gui
