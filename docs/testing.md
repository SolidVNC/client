# Test the SolidVNC client

## Unit tests

```sh
cmake --build build
ctest --test-dir build --output-on-failure
```

`test_viewer` tests `src/viewer`. `test_console` tests `src/cli`.
`tests/support/local_server.cpp` is a small VNC server for these tests.
`solidvnc_server.cpp` in the same directory uses the server of the core, for
the functions that only SolidVNC computers have. `gateway_computer.h` connects
this server to the small gateway from the tests of the core.

The test of the video needs the H.264 functions of the system. Without them, it
does nothing. To make this a failure, set `SOLIDVNC_NEEDS_VIDEO=1`. On Ubuntu,
install the packages `gstreamer1.0-plugins-base` and `gstreamer1.0-plugins-bad`.

## Test the windows with TigerVNC

`tests/gui/run.sh` operates the program as a user does. It has its own
screens, thus it does not use the screen of your computer. On Ubuntu:

```sh
sudo apt-get install tigervnc-standalone-server tigervnc-tools \
  tigervnc-common xvfb xterm openbox xdotool xclip x11-utils hsetroot \
  imagemagick openssl
tests/gui/run.sh build/src/gui/solidvnc screenshots
```

| Part | Contents |
| --- | --- |
| `launcher` | Type an address and a password, use the list of computers, and save a computer |
| `link` | A `vnc://` link, its question, and a link with more arguments |
| `viewer` | Picture, keyboard, mouse, clipboard, menu and full screen |
| `sizes` | The three scaling modes |
| `certificate` | An encrypted connection, a new certificate and a changed one |
| `manager` | Add, find, change and delete saved computers, and connect to them |
| `wake` | Start a computer that is off, from the message and from the connection manager |

One more part, `rdp`, tests an RDP connection. It is not in the default list,
because it needs the server of FreeRDP:

```sh
sudo apt-get install freerdp3-shadow-x11
tests/gui/run.sh build/src/gui/solidvnc screenshots rdp
```

The parts `chat`, `files`, `sound`, `printing`, `recording`, `questions` and
`gateway` need the SolidVNC server of the unit tests. The part `sound` also needs the
package `libasound2t64`, but no sound device. The part `printing` also needs the
packages `cups-daemon` and `cups-client`, but no printer. It starts its own
print server:

```sh
TEST_SERVER=build/tests/test_server tests/gui/run.sh build/src/gui/solidvnc screenshots chat files sound printing recording questions gateway
```

The part `no-manager` is also not in the default list. It uses full screen
without a window manager, which is possible only with the program for Linux.

The part `manager` starts `solidvnc-manager` from the same directory.

To do only some parts, write their names at the end of the command.

The script starts a program for Windows with Wine:

```sh
tests/gui/run.sh build-win7/src/gui/solidvnc.exe screenshots
WINDOWED=yes tests/gui/run.sh build-win95/src/gui/solidvnc.exe screenshots
```

The program for Windows 95 needs `WINDOWED=yes`. In full screen, Wine tells
this program again and again that the mouse area changed. Real Windows does
not do this.

## Test on DOS

The script of the core runs the unit tests in the emulator DOSBox-X.
`tests/dos/gui.sh` operates the windows in the same emulator, with a
TigerVNC server. On Ubuntu:

```sh
sudo apt-get install dosbox-x nasm tigervnc-standalone-server \
  tigervnc-tools tigervnc-common xvfb xdotool x11-utils hsetroot \
  imagemagick openssl
build-dos/_deps/solidvnc_core-src/tests/dos/run.sh build-dos/tests/test_viewer.exe
tests/dos/gui.sh build-dos/src/gui screenshots
```

DOSBox-X has a network card but no driver for it. `tests/dos/ne2000.asm` is a
small driver for this card, only for the test.

## Test on old Macs

The script of the core runs the unit tests for the classic Mac OS in the
simulators of clang-retro. `tests/classic/smoke.py` does the test of the
[next section](#test-the-windows-on-windows-and-macos) there:

```sh
pip install unicorn pillow
build-ppc/_deps/solidvnc_core-src/tests/classic/run.py build-ppc/tests/test_{console,viewer}.bin
tests/classic/smoke.py --core build-ppc/_deps/solidvnc_core-src \
  build-ppc/src/gui/solidvnc-manager.bin screenshot.png
```

`tests/classic/gui.py` does one step after the other, and saves pictures of
the screen. The help text of the script lists the steps.

The simulators are not a real system. `tests/classic/gui.py` draws the
desktop, and the program draws only its windows. There is no simulator for Mac OS
X 10.4. CI builds the programs for PowerPC and 32-bit Intel processors, and
operates only the 64-bit programs of the disk image.

Thus, before a release, also try the program on a Mac or in QEMU with the real
system. You need your own install disc. Do not put files of Apple in a repository
or in CI.

| System | Emulator | How to copy the program |
| --- | --- | --- |
| Mac OS 7.6.1 | `qemu-system-m68k -M q800`, with the ROM file of a Quadra 800 | `hcopy -m SolidVNC.bin :SolidVNC` of hfsutils |
| Mac OS 9.2.1 | `qemu-system-ppc -M mac99,via=pmu` | The same |
| Mac OS X 10.4 | `qemu-system-ppc -M mac99,via=pmu` | A disk image |

Use `-nic user`. The program then finds the VNC server of your computer at the
address `10.0.2.2`. Do these steps:

1. Start the program, and connect to a server that has encryption.
2. Move the mouse until there are sufficient random numbers.
3. Type small and capital letters in the remote computer.
4. Make a saved computer. Stop the program, and start it again.
5. Make sure that the saved computer is there.

For Mac OS X 10.4, open the disk image in the Finder first. Make sure that the
window shows the picture, and install the programs from it. The Finder of this
system cannot read a PNG picture in an icon file, and then stops.

## Test the windows on Windows and macOS

`tests/gui/smoke.py` has its own VNC server. It needs only Python and
Pillow. It connects from the start window. Then it examines the picture on
the screen, the keys and the mouse.

```sh
python -m pip install pillow
python tests/gui/smoke.py solidvnc.exe screenshot.png
python tests/gui/smoke.py solidvnc-manager.exe screenshot-manager.png
```

Do not use the computer during this test. On macOS, the terminal must have
permission to record the screen and to control the computer.

## Test RDP with Windows

`tests/gui/windows_rdp.ps1` connects to the RDP server of the computer that it
operates on. It adds a user and starts the server, thus use it only on a
computer that you do not need. The computer must have Windows Server.

```powershell
tests/gui/windows_rdp.ps1 solidvnc-cli.exe screenshot.png
```

Wine 9 cannot do the sign-in of RDP (Network Level Authentication). It does
not know the newer structure for the user name that Windows 2000 and later
know, and the program stops. With Wine, use a server that has only TLS.

## Test the packages

`tests/packaging` has one script for each system. A script installs the
package, operates the programs and removes the package. Use the scripts only
on a computer that you do not need, because they change the system. On
Windows and macOS, `tests/gui/link.py` also opens a `vnc://` link. On macOS, it first selects
SolidVNC for these links in the options window.

On Debian and Ubuntu, the script for Linux also connects to an RDP server of
FreeRDP, if the system has that server.

```sh
sh tests/packaging/linux.sh solidvnc_0.1.0_amd64.deb
```

## CI

A pull request builds and tests only the parts that changed:

| Change | Jobs |
| --- | --- |
| `src/viewer`, or its tests | All unit tests, and the windows on all systems |
| `src/cli`, or its tests | The unit tests of `src/cli` |
| `src/gui`, `packaging`, or their tests | The windows and the packages on all systems |
| The build files | Everything |
| Documentation | None |

A merge to `main` builds and tests everything, and then publishes the
[latest build](packaging.md#the-latest-build). A tag also makes a
[draft release](packaging.md#make-a-release). CI keeps the MFC library, the
object files and the downloads for the next run. Each run keeps its
screenshots for 7 days.
