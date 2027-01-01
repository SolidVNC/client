#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
"""Use the windows of a program for the classic Mac OS in a simulator.

This adds the windows, the mouse and the keyboard to the simulator of the core,
and saves pictures of the screen. Refer to docs/testing.md.

usage: gui.py [options] program.bin STEP...

Without steps, the program reads one step from each line of the standard input.

The steps are:
  wait SECONDS            Let the program operate.
  shot FILE.png           Save a picture of the screen.
  click X Y               Push the mouse button.
  double X Y              Push the mouse button two times.
  move X Y                Move the mouse.
  type TEXT               Type text. \\n is the Return key.
"""
import argparse
import importlib.util
import os
import pathlib
import queue
import re
import shlex
import struct
import sys
import threading
import time

from PIL import Image, ImageDraw

MOUSE_DOWN, MOUSE_UP, KEY_DOWN, KEY_UP = 1, 2, 3, 4
# The address of the system event mask. It has one bit for each type of event that the program gets.
EVENT_MASK = 0x144
# The codes of the keys on a Mac keyboard.
KEYS = dict(zip("asdfhgzxcv", range(10))) | dict(zip("bqweryt123465=97-80]ou[ip", range(11, 36))) | {
    "\r": 36, "l": 37, "j": 38, "'": 39, "k": 40, ";": 41, "\\": 42, ",": 43, "/": 44, "n": 45, "m": 46, ".": 47,
    "\t": 48, " ": 49, ":": 41}

# The parameters and the result of each function that Desktop supplies, as
# format characters of the module struct. 68k programs put them on the stack.
SIGNATURES = {
    "ShowWindow": "I", "HideWindow": "I", "SelectWindow": "I", "MoveWindow": "Ihhbx", "SizeWindow": "Ihhbx",
    "FindWindow": "II>h", "GlobalToLocal": "I", "LocalToGlobal": "I", "GetMouse": "I", "Button": ">?x",
    "EventAvail": "HI>?x", "GetNextEvent": "HI>?x", "WaitNextEvent": "HIII>?x"}


def read_steps(words):
    """Read the steps of the command line.

    words  The words of all steps.
    Return a list of tuples: the name of the step and its values.
    """
    sizes = {"wait": 1, "shot": 1, "click": 2, "double": 2, "move": 2, "type": 1}
    steps, words = [], list(words)
    while words:
        name = words.pop(0)
        if name not in sizes or len(words) < sizes[name]:
            sys.exit(f"gui.py: the step {name} is not correct")
        steps.append((name, *[words.pop(0) for _ in range(sizes[name])]))
    return steps


def supply_steps(words):
    """Give the steps to Desktop.

    words  The words of all steps. If there are none, read them from the standard input.
    """
    for step in read_steps(words):
        Desktop.steps.put(step)
    for line in [] if words else sys.stdin:
        for step in read_steps(shlex.split(line)):
            Desktop.steps.put(step)
    Desktop.steps.put(("end",))


class Window:
    """A window: its position, its pixels, and if the user can see it."""

    def __init__(self, left, top, width, height):
        """Make a hidden window. The parameters are its area on the screen."""
        self.left, self.top, self.visible = left, top, False
        self.picture = Image.new("RGB", (max(1, width), max(1, height)), "white")

    def resize(self, width, height):
        """Change the size, and keep the pixels."""
        old, self.picture = self.picture, Image.new("RGB", (max(1, width), max(1, height)), "white")
        self.picture.paste(old)

    def contains(self, x, y):
        """Tell if a point of the screen is in the window."""
        return self.visible and 0 <= x - self.left < self.picture.width and 0 <= y - self.top < self.picture.height


class Desktop:
    """A mixin for FakeScreen: windows that the user can see and use."""

    steps = queue.Queue()
    WIDTH, HEIGHT = 832, 624  # The size of a 16-inch monitor of Apple.

    def __init__(self, fake):
        """Make an empty screen.

        fake  The fake system.
        """
        super().__init__(fake)
        self.views = {}   # address -> Window
        self.order = []   # the addresses, from back to front
        self.mouse = (0, 0)
        self.events = []
        self.steps = type(self).steps
        self.ready = 0.0
        self.button = False
        self.traps = {}   # the functions for 68k programs

    # -- the windows ---------------------------------------------------

    def new_window(self, storage, rect, refcon):
        """Do NewCWindow. Refer to FakeScreen."""
        address = super().new_window(storage, rect, refcon)
        top, left, bottom, right = self.rect(rect)
        self.views[address] = Window(left, top, right - left, bottom - top)
        self.order.append(address)
        return address

    def dispose(self, address):
        """Do DisposeWindow."""
        super().dispose(address)
        if self.views.pop(address, None):
            self.order.remove(address)

    def copy_bits(self, source, target, source_rect, target_rect):
        """Do CopyBits from a picture with 32 bits for each pixel."""
        super().copy_bits(source, target, source_rect, target_rect)
        base, row = struct.unpack(">IH", bytes(self.uc.mem_read(source, 6)))
        row &= 0x3FFF
        top, left, bottom, right = self.rect(source_rect)
        view = self.views.get(target - 2)
        if view is None:
            return
        data = bytes(self.uc.mem_read(base + top * row, (bottom - top) * row))
        picture = Image.frombytes("RGBX", (row // 4, bottom - top), data, "raw", "XRGB", row).convert("RGB")
        x, y = self.rect(target_rect)[1::-1]
        view.picture.paste(picture.crop((left, 0, right, bottom - top)), (x, y))

    def change(self, address, change):
        """Change a window, if it exists.

        address  The address of the window.
        change   The function that changes it.
        """
        if address in self.views:
            change(self.views[address])

    def select(self, address):
        """Put a window before all others."""
        if address in self.views:
            self.order.remove(address)
            self.order.append(address)

    def resize(self, address, width, height):
        """Do SizeWindow."""
        self.change(address, lambda view: view.resize(width, height))
        if address in self.views:
            self.uc.mem_write(address + 20, struct.pack(">hh", height, width))

    def window_at(self, x, y):
        """Get the address of the window at a point, or 0."""
        return next((address for address in reversed(self.order) if self.views[address].contains(x, y)), 0)

    def origin(self):
        """Get the position of the window of the drawing port."""
        view = self.views.get(self.port)
        return (view.left, view.top) if view else (0, 0)

    def add_functions(self, functions, arg, sarg, ret):
        """Supply functions of the system.

        functions  The dictionary of the simulator, from a name to a function.
        arg, sarg  The functions that give a parameter of the program.
        ret        The function that gives the result to the program.
        """
        def point(factor):
            v, h = struct.unpack(">hh", bytes(self.uc.mem_read(arg(0), 4)))
            left, top = self.origin()
            self.uc.mem_write(arg(0), struct.pack(">hh", v + factor * top, h + factor * left))

        def find_window():
            # Small structures are in a register.
            y, x = struct.unpack(">hh", struct.pack(">I", arg(0)))
            address = self.window_at(x, y)
            self.uc.mem_write(arg(1), struct.pack(">I", address))
            ret(1 if y < self.MBAR else 3 if address else 0)

        def event_available():
            ret(1 if self.events else 0)

        def next_event():
            ret(self.wait_event(arg(1), time.monotonic_ns() * 60 // 10 ** 9))

        functions.update({
            "ShowWindow": lambda: self.change(arg(0), lambda view: setattr(view, "visible", True)),
            "HideWindow": lambda: self.change(arg(0), lambda view: setattr(view, "visible", False)),
            "SelectWindow": lambda: self.select(arg(0)),
            "MoveWindow": lambda: self.change(arg(0), lambda view: (setattr(view, "left", sarg(1)),
                                                                   setattr(view, "top", sarg(2)))),
            "SizeWindow": lambda: self.resize(arg(0), sarg(1), sarg(2)),
            "FindWindow": find_window,
            "GlobalToLocal": lambda: point(-1),
            "LocalToGlobal": lambda: point(1),
            "GetMouse": lambda: self.uc.mem_write(arg(0), struct.pack(
                ">hh", self.mouse[1] - self.origin()[1], self.mouse[0] - self.origin()[0])),
            "Button": lambda: ret(int(self.button)),
            "StillDown": lambda: ret(int(self.button)),
            "EventAvail": event_available,
            "GetNextEvent": next_event,
            "WaitNextEvent": next_event,
            "MenuKey": lambda: ret(0),
            "GetKeys": lambda: self.uc.mem_write(arg(0), bytes(16)),
        })

    def trap(self, name, arguments, result):
        """Do a call of a 68k program.

        name       The name of the function.
        arguments  The bytes of the parameters. The last parameter is first.
        result     The address for the result.
        Return False if the function is not here.
        """
        if name not in SIGNATURES:
            return False
        if not self.traps:
            self.add_functions(self.traps, lambda index: self.values[index], lambda index: self.values[index],
                               lambda value: self.results.append(value))
        parameters, _, kind = SIGNATURES[name].partition(">")
        kinds = re.findall("[A-Za-z]x?", parameters)
        self.values = struct.unpack(">" + "".join(reversed(kinds)), arguments)[::-1]
        self.results = []
        self.traps[name]()
        if kind:
            self.uc.mem_write(result, struct.pack(">" + kind, self.results[0]))
        return True

    # -- the user ------------------------------------------------------

    def wait_event(self, address, ticks):
        """Do WaitNextEvent, and do the next step when it is time.

        address  The place for the event.
        ticks    The time.
        """
        if not self.events:
            self.do_steps()
        what, message = self.events.pop(0) if self.events else (0, 0)
        if what == KEY_UP and not struct.unpack(">H", self.uc.mem_read(EVENT_MASK, 2))[0] & 1 << KEY_UP:
            print("gui.py: the program does not ask the system for the releases of the keys", flush=True)
            os._exit(1)
        if what in (MOUSE_DOWN, MOUSE_UP):
            self.button = what == MOUSE_DOWN
        x, y = self.mouse
        self.uc.mem_write(address, struct.pack(">HIIhhH", what, message, ticks & 0xFFFFFFFF, y, x, 0))
        if what == 0:
            time.sleep(0.001)
        return int(what != 0)

    def do_steps(self):
        """Do the next step, if the program had sufficient time for the last one."""
        if time.monotonic() < self.ready:
            return
        try:
            name, *values = self.steps.get_nowait()
        except queue.Empty:
            return
        self.ready = time.monotonic() + 0.3
        if name == "end":
            print("all steps are done", flush=True)
            os._exit(1 if self.errors else 0)
        elif name == "wait":
            self.ready = time.monotonic() + float(values[0])
        elif name == "shot":
            self.save(values[0])
        elif name == "type":
            for letter in values[0].replace("\\n", "\r").replace("\\t", "\t"):
                message = KEYS.get(letter.lower(), 0) << 8 | ord(letter)
                self.events += [(KEY_DOWN, message), (KEY_UP, message)]
        else:
            self.mouse = (int(values[0]), int(values[1]))
            self.events += [(MOUSE_DOWN, 0), (MOUSE_UP, 0)] * {"move": 0, "click": 1, "double": 2}[name]

    def save(self, path):
        """Save a picture of the screen.

        path  The path of the PNG file.
        """
        screen = Image.new("RGB", (self.WIDTH, self.HEIGHT), (0x99, 0x99, 0xCC))
        ImageDraw.Draw(screen).rectangle((0, 0, self.WIDTH, self.MBAR - 1), "white")
        for address in self.order:
            view = self.views[address]
            if view.visible:
                screen.paste(view.picture, (view.left, view.top))
        screen.save(path)
        print(f"{path}: {sum(view.visible for view in self.views.values())} windows", flush=True)


def main():
    """Read the command line, and run the program."""
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    retro = os.environ.get("CLANG_RETRO", "/opt/clang-retro")
    parser.add_argument("--core", type=pathlib.Path, required=True, help="the source of SolidVNC core")
    parser.add_argument("--sysroot", type=pathlib.Path, default=pathlib.Path(retro, "sysroots", "macos-classic"))
    parser.add_argument("--settings", help="a directory with files for the folder of the settings")
    parser.add_argument("--first-start", action="store_true", help="the encryption has no random numbers yet")
    parser.add_argument("--timeout", type=int, default=300, help="the time limit in seconds")
    parser.add_argument("program")
    parser.add_argument("steps", nargs="*")
    arguments = parser.parse_args()
    specification = importlib.util.spec_from_file_location("run", arguments.core / "tests/classic/run.py")
    run = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(run)
    files = {} if arguments.first_start else run.read_files(None, None)
    for path in pathlib.Path(arguments.settings).iterdir() if arguments.settings else []:
        files[f"SolidVNC:{path.name}"] = bytearray(path.read_bytes())
    threading.Thread(target=supply_steps, args=(arguments.steps,), daemon=True).start()
    run.simulate(arguments.sysroot / "tools", arguments.program, files, arguments.timeout, Desktop)


if __name__ == "__main__":
    main()
