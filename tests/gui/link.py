# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
"""Open a vnc:// link as a user does, on Windows or macOS. On macOS, also open files.

The system must start the installed program. The program asks a question, and
after the answer it must connect to the server of this script.

Usage: python link.py SCREENSHOT.png [APPLICATION]
    APPLICATION  Only for macOS: the path of the .app directory. macOS has its
                 own program for these links. Thus the script first selects
                 SolidVNC in the options window.
"""
import base64
import io
import json
import os
import signal
import subprocess
import sys
import tempfile
import time
from types import SimpleNamespace

from PIL import Image, ImageChops

from smoke import MacDesktop, Server, WindowsDesktop, eventually, shows_band

WINDOWS = sys.platform == "win32"


def programs():
    """Get the process numbers of the quick launcher."""
    if WINDOWS:
        command = ["tasklist", "/FI", "IMAGENAME eq solidvnc.exe", "/FO", "CSV", "/NH"]
        output = subprocess.run(command, capture_output=True, text=True, check=True).stdout
        return [int(line.split('","')[1]) for line in output.splitlines() if line.startswith('"solidvnc')]
    output = subprocess.run(["pgrep", "-x", "solidvnc"], capture_output=True, text=True, check=False).stdout
    return [int(number) for number in output.split()]


def stop_programs():
    """Stop all quick launchers."""
    for number in programs():
        if WINDOWS:
            subprocess.run(["taskkill", "/F", "/PID", str(number)], check=False)
        else:
            os.kill(number, signal.SIGKILL)


def link_program():
    """Get the path of the application that macOS selects for vnc:// links."""
    script = ('ObjC.import("AppKit"); $.NSWorkspace.sharedWorkspace.URLForApplicationToOpenURL('
              '$.NSURL.URLWithString("vnc://office-pc")).path.js')
    result = subprocess.run(["osascript", "-l", "JavaScript", "-e", script],
                            capture_output=True, text=True, check=False)
    return result.stdout.strip()


def describe(desktop, options):
    """Write the state of macOS to the log, to find the cause of a failure.

    Parameters:
        desktop  The local screen.
        options  The picture of the options window.
    """
    script = ('tell application "System Events" to get {name, name of windows} of '
              "(every process whose background only is false)")
    for command in (["osascript", "-e", script],
                    ["defaults", "read", "com.apple.LaunchServices/com.apple.launchservices.secure", "LSHandlers"]):
        result = subprocess.run(command, capture_output=True, text=True, check=False)
        print(result.stdout + result.stderr, flush=True)
    for picture in (Image.open(options), desktop.screenshot()):
        small = picture.convert("L")
        small.thumbnail((800, 800))
        data = io.BytesIO()
        small.quantize(8).save(data, "PNG", optimize=True)
        print("picture:", base64.b64encode(data.getvalue()).decode(), flush=True)


def link_check_box():
    """Get the position of the check box for links on its page of the options window. The first one has the number 1."""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../src/gui/solidvnc.rc")
    with open(path, encoding="utf-8") as file:
        page = file.read().split("IDD_CONNECTION_PAGE DIALOGEX")[1].split("\nEND")[0]
    boxes = [line for line in page.splitlines() if "AUTOCHECKBOX" in line]
    return next(number for number, line in enumerate(boxes, 1) if "IDC_OPEN_LINKS" in line)


def changed_part(before, after):
    """Get the part of the screen that changed, from 0 to 1.

    Parameters:
        before  The first picture.
        after   The second picture, with the same size.
    """
    counts = ImageChops.difference(before, after).convert("L").histogram()
    return sum(counts[8:]) / sum(counts)


def select_program(desktop, application, output):
    """Select SolidVNC for links, with the keyboard, in the options window of macOS.

    Parameters:
        desktop      The local keyboard.
        application  The .app directory.
        output       The path for the screenshot.
    """
    subprocess.run(["open", application], check=True)
    assert eventually(programs, 60), "The program does not start."
    assert eventually(lambda: shows_band(desktop.screenshot()), 60), "The start window does not open."
    time.sleep(2)
    desktop.prepare(SimpleNamespace(pid=programs()[0]), "SolidVNC")
    time.sleep(1)
    before = desktop.screenshot()
    # Go to Connect, Save, the link to open a file, and the options.
    for letter in ["Tab"] * 4 + ["space"]:
        desktop.key(letter)
    # A slow Mac needs some seconds. Keys before the window opens go to the start window.
    # A small change is only the text cursor or the keyboard focus.
    opened = eventually(lambda: changed_part(before, desktop.screenshot()) > 0.03, 60)
    print("The options window opened." if opened else "The options window did not open.", flush=True)
    time.sleep(1)
    # Go to the names of the pages, and select the second page. A slow Mac can
    # lose or delay keys, thus continue only when the page is on the screen.
    first_page = desktop.screenshot()
    for attempt in range(1, 4):
        for letter in ["Tab"] * 4 + ["Right"]:
            desktop.key(letter)
        if eventually(lambda: changed_part(first_page, desktop.screenshot()) > 0.015):
            break
        print(f"Attempt {attempt}: the second page is not on the screen.", flush=True)
        desktop.prepare(SimpleNamespace(pid=programs()[0]), "SolidVNC")
    time.sleep(1)
    for letter in ["Tab"] * link_check_box() + ["space"]:
        desktop.key(letter)
    time.sleep(1)
    desktop.screenshot().save(output)
    options_window = desktop.screenshot()
    desktop.key("Return")
    # The program saves the options when the window closes.
    eventually(lambda: changed_part(options_window, desktop.screenshot()) > 0.03)
    time.sleep(2)
    stop_programs()


def open_link(port):
    """Tell the system to open a link to this computer.

    Parameters:
        port  The port of the server.
    """
    link = f"vnc://127.0.0.1:{port}/"
    if WINDOWS:
        os.startfile(link)
    else:
        subprocess.run(["open", link], check=True)


def file_program(path):
    """Get the path of the application that macOS selects for a file.

    Parameters:
        path  The path of a file.
    """
    script = ('ObjC.import("AppKit"); $.NSWorkspace.sharedWorkspace.URLForApplicationToOpenURL('
              f'$.NSURL.fileURLWithPath({json.dumps(path)})).path.js')
    result = subprocess.run(["osascript", "-l", "JavaScript", "-e", script],
                            capture_output=True, text=True, check=False)
    return result.stdout.strip()


def test_files(check, application):
    """Open connection files as the Finder does. The program must connect.

    Parameters:
        check        Reports one result.
        application  The .app directory.
    """
    with tempfile.TemporaryDirectory() as directory:
        recording = os.path.join(directory, "an office.svr")
        with open(recording, "wb"):
            pass
        check("macOS selects SolidVNC for recordings",
              eventually(lambda: file_program(recording).endswith(os.path.basename(application)), 60))
        servers = [Server(), Server()]
        # The second file goes to the program that already operates.
        for number, server in enumerate(servers, 1):
            server.start()
            path = os.path.join(directory, f"computer {number}.solidvnc")
            with open(path, "w", encoding="utf-8") as file:
                file.write(f"address = 127.0.0.1::{server.port}\n")
            subprocess.run(["open", path], check=False)
            check(f"connection file {number} connects", eventually(lambda: server.updates, 60))
        check("each file has its own program", len(programs()) == 2)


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

    options = output.replace(".png", "-options.png")
    if application:
        select_program(desktop, application, options)
        check("macOS selects SolidVNC for links",
              eventually(lambda: link_program().endswith(os.path.basename(application)), 60))
        print("The program for links is", link_program(), flush=True)
    open_link(server.port)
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
        open_link(server.port)
        check("the next link has its own program", eventually(lambda: len(programs()) == 2))
        if application:
            stop_programs()
            test_files(check, application)
    finally:
        if failures and application:
            describe(desktop, options)
        stop_programs()
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:3]))
