#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
"""Do the test of tests/gui/smoke.py with a program for the classic Mac OS.

The program operates in the simulator of gui.py.

usage: smoke.py --core DIR [--sysroot DIR] PROGRAM.bin SCREENSHOT.png
"""
import argparse
import pathlib
import subprocess
import sys
import tempfile

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "gui"))
import smoke  # noqa: E402


class SimulatorDesktop(smoke.Desktop):
    """The screen, the mouse and the keyboard of the simulator."""

    KEYS = {"Return": "\\n"}

    def __init__(self, options):
        """Keep the options.

        options  The options for gui.py.
        """
        self.options = options

    def start(self, program, settings):
        self.process = subprocess.Popen(
            [sys.executable, HERE / "gui.py", *self.options, "--settings", settings, program], start_new_session=True,
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        return self.process

    def do(self, *step):
        """Do a step of gui.py.

        step  The words of the step.
        """
        print(*(f"'{word}'" for word in step), file=self.process.stdin, flush=True)

    def screenshot(self):
        with tempfile.TemporaryDirectory() as directory:
            path = f"{directory}/screen.png"
            self.do("shot", path)
            for line in self.process.stdout:
                if line.startswith(path):
                    return Image.open(path).convert("RGB")
        sys.exit("FAIL: the program stopped")

    def click(self, x, y):
        self.do("click", x, y)

    def key(self, letter):
        self.do("type", self.KEYS.get(letter, letter))


def main():
    """Read the command line, and do the test."""
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--core", required=True, help="the source of SolidVNC core")
    parser.add_argument("--sysroot", help="the sysroot macos-classic of clang-retro")
    parser.add_argument("program")
    parser.add_argument("output")
    arguments = parser.parse_args()
    options = ["--core", arguments.core] + (["--sysroot", arguments.sysroot] if arguments.sysroot else [])
    # The simulator is slow, above all on a busy computer.
    smoke.seconds_for_step = 60
    sys.exit(smoke.main(arguments.program, arguments.output, SimulatorDesktop(options)))


if __name__ == "__main__":
    main()
