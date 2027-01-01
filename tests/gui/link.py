# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
"""Open a vnc:// link as a user does, on Windows or macOS.

The system must start the installed program. The program asks a question, and
after the answer it must connect to the server of this script.

Usage: python link.py SCREENSHOT.png [APPLICATION]
    APPLICATION  Only for macOS: the path of the .app directory. macOS has its
                 own program for these links, thus the name is necessary.
"""
import os
import subprocess
import sys
import time
from types import SimpleNamespace

from smoke import MacDesktop, Server, WindowsDesktop, eventually

WINDOWS = sys.platform == "win32"


def programs():
    """Get the process numbers of the quick launcher."""
    if WINDOWS:
        command = ["tasklist", "/FI", "IMAGENAME eq solidvnc.exe", "/FO", "CSV", "/NH"]
        output = subprocess.run(command, capture_output=True, text=True, check=True).stdout
        return [int(line.split('","')[1]) for line in output.splitlines() if line.startswith('"solidvnc')]
    output = subprocess.run(["pgrep", "-x", "solidvnc"], capture_output=True, text=True, check=False).stdout
    return [int(number) for number in output.split()]


def open_link(port, application):
    """Tell the system to open a link to this computer.

    Parameters:
        port         The port of the server.
        application  The .app directory, or None on Windows.
    """
    link = f"vnc://127.0.0.1:{port}/"
    if WINDOWS:
        os.startfile(link)
    else:
        subprocess.run(["open", "-a", application, link], check=True)


def main(output, application=None):
    """Do the test. Return the exit code.

    Parameters:
        output       The path for the screenshot.
        application  The .app directory, or None on Windows.
    """
    server = Server()
    server.start()
    desktop = WindowsDesktop() if WINDOWS else MacDesktop()
    failures = 0

    def check(name, good):
        nonlocal failures
        print(("pass: " if good else "FAIL: ") + name, flush=True)
        failures += not good

    open_link(server.port, application)
    try:
        check("the link starts the program", eventually(programs, 60))
        time.sleep(5)
        desktop.screenshot().save(output)
        check("the program does not connect without an answer", server.updates == 0)
        for number in programs()[:1]:
            desktop.prepare(SimpleNamespace(pid=number), "solidvnc")
        time.sleep(1)
        desktop.key("y")
        check("the answer Yes connects", eventually(lambda: server.updates))
        # macOS gives the next link to the program that already operates.
        open_link(server.port, application)
        check("the next link has its own program", eventually(lambda: len(programs()) == 2))
    finally:
        for number in programs():
            if WINDOWS:
                subprocess.run(["taskkill", "/F", "/PID", str(number)], check=False)
            else:
                os.kill(number, 9)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:3]))
