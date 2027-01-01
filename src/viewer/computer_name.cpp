// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/computer_name.h"

#ifdef _WIN32
#include <windows.h>
#elif !defined(__MSDOS__)
#include <unistd.h>
#endif

namespace solidvnc::viewer {

std::string computerName() {
    char name[256] = "";
#ifdef _WIN32
    DWORD size = sizeof name;
    if (!GetComputerNameA(name, &size)) name[0] = '\0';
#elif !defined(__MSDOS__)
    if (gethostname(name, sizeof name - 1) != 0) name[0] = '\0';
#endif
    return name[0] != '\0' ? name : "SolidVNC";
}

}  // namespace solidvnc::viewer
