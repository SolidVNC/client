# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
"""The window of the disk image, for dmgbuild. build.sh gives these values:

image   The directory with the applications.
source  The directory of this file.
icon    The path of the icon of the disk.
"""
from pathlib import Path

files = [str(path) for path in sorted(Path(defines["image"]).glob("*.app"))]  # noqa: F821
symlinks = {"Applications": "/Applications"}
filesystem = "HFS+"
format = "UDZO"

# dmgbuild also uses the file background@2x.png.
background = str(Path(defines["source"], "background.png"))  # noqa: F821
icon = defines["icon"]  # noqa: F821
# The picture has 680 x 440 points. The title bar has 28.
window_rect = ((200, 200), (680, 468))
icon_size = 112
text_size = 13
icon_locations = {
    "SolidVNC.app": (135, 232),
    "SolidVNC Quick Launcher.app": (305, 232),
    "Applications": (555, 232),
}
