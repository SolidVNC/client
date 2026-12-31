// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <afxwin.h>

#include "solidvnc/base/framebuffer.h"

namespace solidvnc::gui {

/** The line icons. To add one, also add its lines in artwork.cpp. */
enum class Icon {
    Computer, Group, Grid, Clock, Options, Info, Eye, Lock, Person, Menu, Share, Warning, Plus, Search,
    Count  ///< The number of icons. This is not an icon.
};

/**
 * Draw a picture in its actual size.
 * @param dc        The target.
 * @param position  The top left corner.
 * @param picture   The picture.
 */
void drawPicture(CDC& dc, CPoint position, const Framebuffer& picture);

/**
 * Draw an icon in the center of an area.
 * @param dc          The target.
 * @param area        The area. The shorter side gives the size.
 * @param icon        The icon.
 * @param color       The color of the lines.
 * @param background  The color of the area.
 */
void drawIcon(CDC& dc, const CRect& area, Icon icon, COLORREF color, COLORREF background);

/**
 * Get the width of the logo with the name.
 * @param height  The height.
 */
int logoWidth(int height);

/**
 * Draw the logo with the name.
 * @param dc          The target.
 * @param position    The top left corner.
 * @param height      The height.
 * @param background  The color below the logo. It must be light.
 */
void drawLogo(CDC& dc, CPoint position, int height, COLORREF background);

}  // namespace solidvnc::gui
