#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
"""Make the MacBinary file for the classic Mac OS. It needs Pillow.

The file is one program for 68k and PowerPC processors. It contains its icon,
its version, and the license texts.

usage: build.py --toolchain DIR 68K PPC OUTPUT.bin

  DIR         The directory of clang-retro.
  68K, PPC    The directories with solidvnc-manager.bin for the two processors.
              The second one also has third-party.txt.
  OUTPUT.bin  The path for the MacBinary file.
"""
import argparse
import pathlib
import struct
import subprocess
import sys

from PIL import Image

SOURCE = pathlib.Path(__file__).resolve().parents[2]
NAME, CREATOR = "SolidVNC", b"SVnc"
# The program needs 10 MB. With more memory, it makes larger pictures.
MINIMUM, PREFERRED = 10 * 1024 * 1024, 20 * 1024 * 1024
HAS_BUNDLE = 0x20  # The Finder reads the icons from the program.
FIRST = 128        # The number of the first resource of each type.
# The texts of clang-retro for the libraries in the program.
LICENSES = ("mac-sdk/LICENSE", "mac-sdk/COPYING.multiversal", "picolibc/COPYING.picolibc", "llvm/llvm-LICENSE.TXT")
ROMAN_LIMIT = 32000  # Programs for the classic Mac OS cannot show a longer text.


def system_palette():
    """Get the 256 colors of the classic Mac OS as a list of red, green and blue values."""
    steps = range(255, -1, -51)
    cube = [(red, green, blue) for red in steps for green in steps for blue in steps][:-1]
    ramp = (0xEE, 0xDD, 0xBB, 0xAA, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11)
    reds, greens = [(v, 0, 0) for v in ramp], [(0, v, 0) for v in ramp]
    blues, grays = [(0, 0, v) for v in ramp], [(v, v, v) for v in ramp]
    return cube + reds + greens + blues + grays + [(0, 0, 0)]


def bits(image):
    """Get the rows of a picture with one bit for each pixel. Black is 1.

    image  The picture, in the mode "1".
    """
    return bytes(value ^ 0xFF for value in image.tobytes())


def icon_resources(path):
    """Make the icons of the program in all necessary forms.

    path  The Windows icon.
    Return the resources.
    """
    flat = [value for color in system_palette() for value in color]
    palette = Image.new("P", (1, 1))
    palette.putpalette(flat)
    resources = []
    for side, mono, color in ((32, b"ICN#", b"icl8"), (16, b"ics#", b"ics8")):
        icon = Image.open(path)
        icon.size = (side, side)
        icon = icon.convert("RGBA")
        opaque = icon.getchannel("A").point(lambda alpha: 255 if alpha > 127 else 0)
        picture = Image.composite(icon.convert("RGB"), Image.new("RGB", icon.size, "white"), opaque)
        outline = Image.eval(opaque, lambda value: 255 - value).convert("1", dither=Image.Dither.NONE)
        black = picture.convert("L").point(lambda value: 255 if value > 127 else 0).convert("1")
        resources.append((mono, FIRST, bits(black) + bits(outline)))
        resources.append((color, FIRST, picture.quantize(palette=palette, dither=Image.Dither.NONE).tobytes()))
    return resources


def version_resource(version, text):
    """Make the version that the Finder shows.

    version  The version, for example "1.2.3".
    text     The long text.
    """
    major, minor, patch = (int(part) for part in version.split("."))
    short, text = version.encode("mac_roman"), text.encode("mac_roman")
    number = bytes([major // 10 << 4 | major % 10, min(minor, 9) << 4 | min(patch, 9), 0x80, 0])
    return number + struct.pack(">h", 0) + bytes([len(short)]) + short + bytes([len(text)]) + text


def text_resources(text):
    """Put a long text in resources that the programs of the time can show.

    text  The text.
    """
    data = text.replace("\r\n", "\n").replace("\n", "\r").encode("mac_roman", "replace")
    parts = [data[at:at + ROMAN_LIMIT] for at in range(0, len(data), ROMAN_LIMIT)]
    return [(b"TEXT", FIRST + number, part) for number, part in enumerate(parts)]


def notices(programs, sysroot):
    """Collect the license texts.

    programs  The directory with third-party.txt.
    sysroot   The directory of clang-retro for the classic Mac OS.
    """
    texts = [path.read_text("utf-8") for path in (SOURCE / "COPYRIGHT.md", SOURCE / "LICENSE", programs / "third-party.txt")]
    texts += [(sysroot / "share/licenses" / name).read_text("utf-8") for name in LICENSES]
    return f"\n{'=' * 72}\n\n".join(texts)


def main():
    """Read the command line, and make the file."""
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--toolchain", type=pathlib.Path, required=True)
    parser.add_argument("m68k", type=pathlib.Path)
    parser.add_argument("ppc", type=pathlib.Path)
    parser.add_argument("output", type=pathlib.Path)
    options = parser.parse_args()
    sysroot = options.toolchain / "sysroots/macos-classic"
    link = sysroot / "tools/link"
    sys.path.insert(0, str(link))
    import macres  # It comes from clang-retro.

    options.output.parent.mkdir(parents=True, exist_ok=True)
    program = "solidvnc-manager.bin"
    subprocess.run([sys.executable, link / "fatlink.py", "-o", options.output, options.m68k / program,
                    options.ppc / program], check=True)
    _, kind, _, data, fork = macres.read_macbinary(options.output.read_bytes())
    version = subprocess.run([SOURCE / "packaging/version.sh"], check=True, capture_output=True, text=True).stdout.strip()

    resources = []
    for name, number, body in macres.read_resource_fork(fork):
        if name == b"SIZE":
            body = body[:2] + struct.pack(">II", PREFERRED, MINIMUM)
        resources.append((name, number, body))
    resources += icon_resources(SOURCE / "src/gui/res/solidvnc.ico")
    # The bundle connects the local number 0 of the icon with its resources.
    resources.append((b"FREF", FIRST, struct.pack(">4sHB", kind, 0, 0)))
    resources.append((b"BNDL", FIRST, struct.pack(">4sHH", CREATOR, 0, 1) + b"".join(
        struct.pack(">4sHHH", name, 0, 0, FIRST) for name in (b"ICN#", b"FREF"))))
    resources.append((CREATOR, 0, bytes([len(NAME)]) + NAME.encode()))
    resources.append((b"vers", 1, version_resource(version, f"{version}, (C) the SolidVNC project")))
    resources.append((b"vers", 2, version_resource(version, f"{NAME} {version}")))
    resources += text_resources(notices(options.ppc, sysroot))

    result = bytearray(macres.macbinary(NAME, kind, CREATOR, data, macres.resource_fork(resources)))
    result[73] = HAS_BUNDLE
    struct.pack_into(">H", result, 124, macres.crc16_xmodem(result[:124]))
    options.output.write_bytes(result)
    print(f"{options.output}: {len(result)} bytes")


if __name__ == "__main__":
    main()
