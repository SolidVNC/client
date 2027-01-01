#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
"""Show the window of a disk image also in Mac OS X 10.4 and 10.5.

The Finder of these systems keeps the picture, the size of the icons and the
place of the window in other records than the later ones. dmgbuild writes only
the records for the later ones, thus this script adds the others.

usage: old_finder.py IMAGE.dmg

It operates on macOS, and needs the parts of dmgbuild.
"""
import pathlib
import re
import struct
import subprocess
import sys
import tempfile

from ds_store import DSStore
from mac_alias import Alias

# The distance of the window from the corner of the screen. This is good for 800 x 600 points.
LEFT, TOP = 60, 60


def hdiutil(*arguments):
    """Operate hdiutil.

    arguments  The arguments.
    """
    subprocess.run(["hdiutil", *map(str, arguments)], check=True, stdout=subprocess.DEVNULL)


def old_records(bounds, icon_size, text_size, alias):
    """Make the records of the old Finder.

    bounds     The place of the window, for example "{{200, 200}, {680, 468}}".
    icon_size  The size of the icons.
    text_size  The size of the text.
    alias      The data that finds the picture.
    Return the names, and the types with the contents.
    """
    width, height = (int(number) for number in re.findall(r"\d+", bounds)[2:])
    return {
        "fwi0": ("blob", struct.pack(">4H4sI", TOP, LEFT, TOP + height, LEFT + width, b"icnv", 0)),
        # The window has its own settings. Without this, the Finder ignores the records below.
        "ICVO": ("bool", True),
        "BKGD": ("blob", struct.pack(">4sII", b"PctB", len(alias), 0)),
        "pict": ("blob", alias),
        # The icons keep their position, and have their names below them.
        "icvo": ("blob", struct.pack(">4sH4s4s12x", b"icv4", icon_size, b"none", b"botm")),
        "icvt": ("shor", text_size),
    }


def main(image):
    """Change the disk image.

    image  The path of the disk image.
    """
    with tempfile.TemporaryDirectory() as directory:
        work = pathlib.Path(directory)
        volume, copy = work / "volume", work / "copy.dmg"
        hdiutil("convert", image, "-format", "UDRW", "-o", copy)
        hdiutil("attach", copy, "-nobrowse", "-mountpoint", volume)
        try:
            alias = Alias.for_file(str(next(volume.glob(".background*")))).to_bytes()
            with DSStore.open(str(volume / ".DS_Store"), "r+") as store:
                window = store["."]
                icons = window["icvp"]
                records = old_records(window["bwsp"]["WindowBounds"], int(icons["iconSize"]), int(icons["textSize"]), alias)
                for name, record in records.items():
                    window[name] = record
        finally:
            hdiutil("detach", volume)
        hdiutil("convert", copy, "-ov", "-format", "UDZO", "-o", image)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
