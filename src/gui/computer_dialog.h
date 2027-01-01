// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <afxwin.h>

#include <string>

#include "viewer/computer_list.h"

namespace solidvnc::gui {

/**
 * Show the window with all settings of a saved computer, and save the
 * changes. The window opens again if a value is not correct.
 * @param computer  The computer. It receives the changes. If the list has
 *     its name, the function changes this entry. If not, it adds one.
 * @param computers  The list.
 * @param locked     The settings that the user cannot change.
 * @param parent     The window below the new window.
 * @return True if the list has the changes.
 */
bool editComputer(viewer::SavedConnection& computer, viewer::ComputerList& computers,
                  const viewer::LockedSettings& locked, CWnd* parent);

}  // namespace solidvnc::gui
