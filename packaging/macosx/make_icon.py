#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
"""Make an icon for Mac OS X 10.4. This system cannot read the icon for macOS 11.

usage: make_icon.py INPUT.icns OUTPUT.icns

It needs Pillow.
"""
import struct
import sys

from PIL import Image

# The sizes, and the names of the colors and the mask in the file.
SIZES = ((16, b"is32", b"s8mk"), (32, b"il32", b"l8mk"), (48, b"ih32", b"h8mk"), (128, b"it32", b"t8mk"))
MAX_RUN, MAX_TEXT = 130, 128


def compress(data):
    """Compress the values of one color with the method of the icon file.

    data  The values.
    """
    result, start, at = bytearray(), 0, 0

    def add_text(end):
        """Add the values from start to end, which are not equal."""
        for first in range(start, end, MAX_TEXT):
            part = data[first:min(first + MAX_TEXT, end)]
            result.append(len(part) - 1)
            result.extend(part)

    while at < len(data):
        end = at
        while end < len(data) and data[end] == data[at] and end - at < MAX_RUN:
            end += 1
        if end - at >= 3:
            add_text(at)
            result += bytes([0x80 + end - at - 3, data[at]])
            start = end
        at = end
    add_text(len(data))
    return bytes(result)


def main(source, target):
    """Make the icon file.

    source  The path of the icon for macOS 11.
    target  The path of the new icon.
    """
    picture = Image.open(source).convert("RGBA")
    parts = []
    for side, colors, mask in SIZES:
        small = picture.resize((side, side), Image.Resampling.LANCZOS)
        *channels, alpha = small.split()
        prefix = bytes(4) if side == 128 else b""
        parts.append((colors, prefix + b"".join(compress(channel.tobytes()) for channel in channels)))
        parts.append((mask, alpha.tobytes()))
    body = b"".join(name + struct.pack(">I", len(data) + 8) + data for name, data in parts)
    with open(target, "wb") as file:
        file.write(b"icns" + struct.pack(">I", len(body) + 8) + body)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(*sys.argv[1:])
