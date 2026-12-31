// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <afxwin.h>

#include "solidvnc/base/session.h"

namespace solidvnc::gui {

/**
 * Make a Windows cursor from a remote pointer shape.
 * @param cursor  The shape.
 * @return The cursor. Delete it with DestroyCursor(). It is null if the function failed.
 */
HCURSOR makeCursor(const CursorImage& cursor);

/** Make a cursor with the shape of a small dot. */
HCURSOR makeDotCursor();

}  // namespace solidvnc::gui
