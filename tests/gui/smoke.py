# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
"""Test the start window and the viewer window on Windows, macOS or Linux.

The script has its own small VNC server. Thus it needs only Python and
Pillow, and it can test a computer that has no TigerVNC server. It examines
that the start window connects, that the picture is on the screen, and that
keys and clicks come to the server.

If the name of the program contains "manager", the script opens the
connection from the list of saved computers.

Usage: python smoke.py PROGRAM SCREENSHOT.png
"""
import ctypes
import os
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

WIDTH, HEIGHT = 400, 300
# The colors of the four quarters of the remote screen (red, green, blue).
COLORS = [(200, 40, 40), (40, 160, 40), (40, 40, 200), (230, 200, 40)]
# The color of the band at the top of the start window.
BAND_COLOR = (214, 228, 255)
# The maximum time for each step. A test for a slow computer can change this.
seconds_for_step = 20


class Server(threading.Thread):
    """A VNC server for one viewer. It shows four colors and keeps the input."""

    def __init__(self):
        super().__init__(daemon=True)
        self.listener = socket.create_server(("127.0.0.1", 0))
        self.port = self.listener.getsockname()[1]
        self.keys = []
        self.clicks = []
        self.updates = 0
        self.format = (32, 24, 0, 1, 255, 255, 255, 16, 8, 0)

    def read(self, length):
        """Read bytes from the viewer.

        Parameters:
            length  The number of bytes.
        """
        data = b""
        while len(data) < length:
            part = self.peer.recv(length - len(data))
            if not part:
                raise ConnectionError
            data += part
        return data

    def picture(self):
        """Get a full update with the pixel format that the viewer selected."""
        big_endian = self.format[2]
        shifts = self.format[7:10]
        maxima = self.format[4:7]
        assert self.format[0] == 32, "The viewer must use 32-bit pixels."
        pixels = []
        for color in COLORS:
            value = sum(c * m // 255 << s for c, m, s in zip(color, maxima, shifts))
            pixels.append(struct.pack(">I" if big_endian else "<I", value))
        top = (pixels[0] * (WIDTH // 2) + pixels[1] * (WIDTH // 2)) * (HEIGHT // 2)
        bottom = (pixels[2] * (WIDTH // 2) + pixels[3] * (WIDTH // 2)) * (HEIGHT // 2)
        return struct.pack(">BxHHHHHi", 0, 1, 0, 0, WIDTH, HEIGHT, 0) + top + bottom

    def run(self):
        """Operate the protocol until the viewer goes away."""
        self.peer, _ = self.listener.accept()
        try:
            self.peer.sendall(b"RFB 003.008\n")
            self.read(12)
            self.peer.sendall(b"\x01\x01")  # One method: no security
            self.read(1)
            self.peer.sendall(bytes(4))
            self.read(1)
            name = b"smoke test"
            pixel_format = struct.pack(">BBBBHHHBBB3x", *self.format)
            self.peer.sendall(struct.pack(">HH", WIDTH, HEIGHT) + pixel_format
                              + struct.pack(">I", len(name)) + name)
            while True:
                self.message(self.read(1)[0])
        except (ConnectionError, OSError):
            pass

    def message(self, kind):
        """Read one message of the viewer.

        Parameters:
            kind  The message type.
        """
        if kind == 0:
            self.format = struct.unpack(">BBBBHHHBBB", self.read(19)[3:16])
        elif kind == 2:
            self.read(4 * struct.unpack(">xH", self.read(3))[0])
        elif kind == 3:
            incremental = self.read(9)[0]
            if not incremental or self.updates == 0:
                self.peer.sendall(self.picture())
                self.updates += 1
        elif kind == 4:
            down, symbol = struct.unpack(">BxxI", self.read(7))
            self.keys.append((symbol, bool(down)))
        elif kind == 5:
            buttons, x, y = struct.unpack(">BHH", self.read(5))
            if buttons:
                self.clicks.append((buttons, x, y))
        elif kind == 6:
            self.read(struct.unpack(">3xI", self.read(7))[0])


class Desktop:
    """The base class for the local screen, mouse and keyboard."""

    def start(self, program, settings):
        """Start the program.

        Parameters:
            program   The path of the program.
            settings  The directory for its settings.
        """
        return subprocess.Popen([os.path.abspath(program)], start_new_session=True,
                                env=dict(os.environ, SOLIDVNC_CONFIG_DIR=settings))

    def prepare(self, process, title):
        """Put a window at the front.

        Parameters:
            process  The program.
            title    The title of the window.
        """

    def screenshot(self):
        """Get a picture of the full screen."""
        from PIL import ImageGrab
        return ImageGrab.grab().convert("RGB")

    def windows(self):
        """Get a list of all windows on the screen as text, or an empty text if this is not possible."""
        return ""

    def scale(self, picture):
        """Get the number of pixels for each unit of the mouse position."""
        return 1


class WindowsDesktop(Desktop):
    """Uses the functions of user32."""

    def prepare(self, process, title):
        user32 = ctypes.windll.user32
        user32.SetProcessDPIAware()
        window = user32.FindWindowW(None, title)
        assert window, f"There is no window with the title {title}."
        # Windows does not let a different program move the keyboard. Thus put
        # the window above all others (-1), then click its title bar. Do not use
        # the Alt key, because it opens the menu of the window.
        user32.SetWindowPos(ctypes.c_void_p(window), ctypes.c_void_p(-1), 0, 0, 0, 0, 0x0003)
        place = (ctypes.c_long * 4)()
        user32.GetWindowRect(ctypes.c_void_p(window), place)
        self.click((place[0] + place[2]) // 2, place[1] + 12)

    def click(self, x, y):
        user32 = ctypes.windll.user32
        user32.SetCursorPos(x, y)
        time.sleep(0.2)
        user32.mouse_event(2, 0, 0, 0, 0)
        time.sleep(0.1)
        user32.mouse_event(4, 0, 0, 0, 0)

    def key(self, letter):
        user32 = ctypes.windll.user32
        code = 0x0D if letter == "Return" else ord(letter.upper())
        scan = user32.MapVirtualKeyW(code, 0)
        user32.keybd_event(code, scan, 0, 0)
        time.sleep(0.05)
        user32.keybd_event(code, scan, 2, 0)


class MacDesktop(Desktop):
    """Uses AppleScript, and the events of Core Graphics."""

    class Point(ctypes.Structure):
        _fields_ = [("x", ctypes.c_double), ("y", ctypes.c_double)]

    def __init__(self):
        path = "/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices"
        self.graphics = ctypes.CDLL(path)
        self.graphics.CGEventCreateMouseEvent.restype = ctypes.c_void_p
        self.graphics.CGEventCreateMouseEvent.argtypes = [
            ctypes.c_void_p, ctypes.c_uint32, self.Point, ctypes.c_uint32]
        self.graphics.CGEventCreateKeyboardEvent.restype = ctypes.c_void_p
        self.graphics.CGEventCreateKeyboardEvent.argtypes = [
            ctypes.c_void_p, ctypes.c_uint16, ctypes.c_bool]
        self.graphics.CGEventPost.argtypes = [ctypes.c_uint32, ctypes.c_void_p]
        self.graphics.CGMainDisplayID.restype = ctypes.c_uint32
        self.graphics.CGDisplayPixelsWide.restype = ctypes.c_size_t

    def prepare(self, process, title):
        def bring_to_front():
            """Tell if System Events put the program at the front."""
            # The connection manager starts one more process for the viewer.
            children = subprocess.run(["pgrep", "-P", str(process.pid)], capture_output=True, text=True)
            number = (children.stdout.split() or [process.pid])[-1]
            script = ('tell application "System Events" to set frontmost of '
                      f"(first process whose unix id is {number}) to true")
            return subprocess.run(["osascript", "-e", script], timeout=30, check=False).returncode == 0

        # The window can be on the screen before System Events knows the program.
        assert eventually(bring_to_front), "macOS does not know the program."

    def windows(self):
        script = """
            ObjC.import("CoreGraphics");
            const list = ObjC.castRefToObject($.CGWindowListCopyWindowInfo($.kCGWindowListOptionOnScreenOnly, 0));
            ObjC.deepUnwrap(list).map(w => [w.kCGWindowOwnerName, w.kCGWindowLayer,
                                            JSON.stringify(w.kCGWindowBounds)].join(" ")).join("\\n");"""
        return subprocess.run(["osascript", "-l", "JavaScript", "-e", script],
                              capture_output=True, text=True, timeout=30, check=False).stdout

    def scale(self, picture):
        display = self.graphics.CGMainDisplayID()
        return picture.width / self.graphics.CGDisplayPixelsWide(display)

    def click(self, x, y):
        for kind in (5, 1, 2):  # Move, button down, button up
            event = self.graphics.CGEventCreateMouseEvent(None, kind, self.Point(x, y), 0)
            self.graphics.CGEventPost(0, event)
            time.sleep(0.2)

    def key(self, letter):
        codes = {"a": 0, "y": 16, "Return": 36, "Tab": 48, "space": 49, "Right": 124}
        for down in (True, False):
            event = self.graphics.CGEventCreateKeyboardEvent(None, codes[letter], down)
            self.graphics.CGEventPost(0, event)
            time.sleep(0.1)


class LinuxDesktop(Desktop):
    """Uses xdotool."""

    def click(self, x, y):
        subprocess.run(["xdotool", "mousemove", str(x), str(y), "sleep", "0.2", "click", "1"], check=True)

    def key(self, letter):
        subprocess.run(["xdotool", "key", letter], check=True)

    def screenshot(self):
        from PIL import Image
        with tempfile.NamedTemporaryFile(suffix=".png") as file:
            subprocess.run(["import", "-window", "root", file.name], check=True)
            return Image.open(file.name).convert("RGB")


def stop(process):
    """Stop a program and the programs that it started.

    Parameters:
        process  The program.
    """
    if sys.platform == "win32":
        subprocess.run(["taskkill", "/F", "/T", "/PID", str(process.pid)], capture_output=True, check=False)
    else:
        os.killpg(process.pid, signal.SIGKILL)
    process.wait()


def eventually(condition, seconds=None):
    """Wait until a condition is true. Tell if that occurred.

    Parameters:
        condition  The function to call.
        seconds    The maximum time, or None for the usual time.
    """
    end = time.time() + (seconds or seconds_for_step)
    while time.time() < end:
        if condition():
            return True
        time.sleep(0.1)
    return False


def shows_band(picture):
    """Tell if the band of the start window is on the screen.

    The logo is too small for this test, because the icons of a Mac have the
    same colors.

    Parameters:
        picture  The screenshot.
    """
    data = picture.tobytes()
    count = sum(1 for i in range(0, len(data), 3)
                if all(abs(data[i + part] - BAND_COLOR[part]) < 20 for part in range(3)))
    return count >= 5000


def find_colors(picture):
    """Find the middle of each color on the screen. A color can be missing.

    A screen can have a color profile, thus the colors are not exact.

    Parameters:
        picture  The screenshot.
    """
    small = picture.resize((picture.width // 4, picture.height // 4), 0)
    pixels = small.load()
    result = []
    for color in COLORS:
        points = [(x, y) for y in range(small.height) for x in range(small.width)
                  if all(abs(a - b) < 45 for a, b in zip(pixels[x, y], color))]
        # Half of the correct area is sufficient, because other colors can be similar.
        if len(points) < WIDTH * HEIGHT / 4 / 16 / 2:
            result.append(None)
            continue
        xs, ys = sorted(p[0] for p in points), sorted(p[1] for p in points)
        result.append((xs[len(xs) // 2] * 4, ys[len(ys) // 2] * 4))
    return result


def main(program, output, desktop=None):
    """Do the test. Return the exit code.

    Parameters:
        program  The path of the viewer.
        output   The path for the screenshot.
        desktop  The screen, the mouse and the keyboard, or None for those of this computer.
    """
    server = Server()
    server.start()
    desktops = {"win32": WindowsDesktop, "darwin": MacDesktop}
    desktop = desktop or desktops.get(sys.platform, LinuxDesktop)()
    failures = []

    def check(name, good):
        print(("pass: " if good else "FAIL: ") + name, flush=True)
        if not good:
            failures.append(name)

    with tempfile.TemporaryDirectory() as settings:
        # The start window shows the last computer, and the manager selects the
        # first one. Thus the Return key connects.
        address = f"127.0.0.1::{server.port}"
        manager = "manager" in os.path.basename(program)
        name, text, title = (
            ("computers.txt", f"[smoke test]\naddress = {address}\n", "SolidVNC connection manager")
            if manager else ("recent.txt", address + "\n", "SolidVNC"))
        with open(os.path.join(settings, name), "w", encoding="utf-8") as file:
            file.write(text)
        process = desktop.start(program, settings)
        try:
            # A Mac translates an Intel program at its first start. This is slow.
            visible = eventually(lambda: shows_band(desktop.screenshot()), 60)
            # macOS does not always put a program from a terminal above the other windows.
            desktop.prepare(process, title)
            check("the start window is on the screen",
                  visible or eventually(lambda: shows_band(desktop.screenshot())))
            time.sleep(1)
            desktop.screenshot().save(os.path.splitext(output)[0] + "-start.png")
            desktop.key("Return")
            check("the viewer connects and asks for the picture", eventually(lambda: server.updates))
            time.sleep(2)
            desktop.prepare(process, "smoke test - SolidVNC (F8 opens the menu)")
            picture, places = None, []

            def shows_picture():
                """Tell if the remote picture is on the screen, and keep the screenshot."""
                nonlocal picture, places
                picture = desktop.screenshot()
                places = find_colors(picture)
                return all(places)

            started = time.time()
            visible = eventually(shows_picture)
            picture.save(output)
            check("the remote picture is on the screen", visible)
            print(f"The picture came after {time.time() - started:.1f} seconds." if visible
                  else "The windows from front to back:\n" + desktop.windows())
            if all(places):
                scale = desktop.scale(picture)
                x, y = places[0]
                desktop.click(int(x / scale), int(y / scale))
                check("the server gets a click", eventually(lambda: server.clicks))
                if server.clicks:
                    _, x, y = server.clicks[0]
                    print(f"The click is at {x}, {y}.")
                    check("the click has the correct position",
                          abs(x - WIDTH // 4) < 20 and abs(y - HEIGHT // 4) < 20)
            desktop.key("a")
            check("the server gets a key", eventually(
                lambda: (ord("a"), True) in server.keys and (ord("a"), False) in server.keys))
            print("keys:", server.keys)
            check("the viewer continues to operate", process.poll() is None)
        finally:
            stop(process)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:3]))
