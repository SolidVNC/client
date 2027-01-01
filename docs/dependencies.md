# Dependencies

`cmake/dependencies.cmake` and `cmake/mfc.cmake` give the exact commit of
each dependency.

| Name | License | Used in |
| --- | --- | --- |
| [SolidVNC core](https://github.com/solidvnc/core) | The same as this project | All programs |
| [clang-retro MFC](https://github.com/clang-retro/mfc) | Apache-2.0 with LLVM exception | `solidvnc` |
| [FreeRDP](https://www.freerdp.com) 3 | Apache-2.0 | All programs for RDP, without those for DOS and Windows 95 |
| [OpenSSL](https://www.openssl.org) 3 | Apache-2.0 | FreeRDP |
| [doctest](https://github.com/doctest/doctest) | MIT | The tests only |

The packages contain FreeRDP and OpenSSL. A build for your own Linux computer
can use those of the system. The script `third_party/freerdp/build.sh` of the core builds them, and
makes sure that OpenSSL loads no other library and no configuration.

The core has more dependencies. Refer to its
[list](https://github.com/solidvnc/core/blob/main/docs/dependencies.md).
Each [package](packaging.md) has the license notices in `third-party.txt`.

The programs for DOS also contain lwIP, picolibc and DOS/32A from
clang-retro. The list of the core gives their licenses. A release for DOS
must show them, and this text: "This product uses DOS/32 Advanced DOS
Extender technology."

The programs for old Macs contain libc++ from clang-retro. Those for the
classic Mac OS also contain picolibc and the start code of mac-sdk.
`packaging/macos-classic/build.py` adds their licenses to the program.

`cmake/clang-retro.cmake` is a copy from the
[clang-retro CMake template](https://github.com/clang-retro/cmake-template).
It is in the public domain (The Unlicense).

A dependency must permit use in the AGPL version and in the commercial
version. Thus GPL and AGPL libraries from other projects are not possible.

## Changes to MFC

CMake applies the files in `patches` to MFC:

| Patch | Function |
| --- | --- |
| `0001-window-focus-and-keys.patch` | Prevents a failure when X11 refuses the focus. Gives the keyboard back to a dialog when the window below it gets the focus. Releases an Alt key that X11 did not report. Tells a window on Linux and macOS when a different program becomes active. |
| `0002-dialogs.patch` | Lets the Tab key leave a combo box. Gives the keyboard to the default button of a message box, and not to the first one. Makes the buttons of a message box larger on a high-resolution screen. |
| `0003-dos.patch` | Makes MFC compile with the present DOS sysroot. Reads the keys up and down from the keyboard interrupt. Adds the mouse wheel. Makes windows, fonts and pictures faster on a slow computer. |
| `0004-program-path.patch` | Lets a program on Linux find its resources when the shell finds the program in `PATH`. |
| `0005-window-size.patch` | Ignores a late report from X11 about an old size of a window. Without this, a program with full screen and no window manager changes its size again and again. |
| `0006-quiet-windows.patch` | Lets a window on Linux and macOS open without the keyboard, for example for a chat message. |
| `0007-byte-order.patch` | Makes the property sheets, the file dialogs and the image lists correct on a PowerPC and a 68k processor. Without it, windows have no title bar and the computers have no pictures. |
| `0008-mac-keyboard.patch` | Makes a window active again when macOS gives the keyboard back to the program. Without it, a dialog sometimes gets no keys. |
| `0009-mac-key-releases.patch` | Gets the releases of keys from the classic Mac OS. Without it, a letter stays down on the remote computer, and some capital letters become small. |

Remove a patch when MFC contains the change.
