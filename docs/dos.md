# SolidVNC on DOS

The DOS version has the same windows as the other systems.

<p align="center"><img src="images/dos-manager.png" alt="The connection manager on DOS" width="640"></p>

## What you must have

- A 386 or later processor with a coprocessor. A 486DX or later is better.
- 16 MB of memory. 32 MB is better.
- A video card with VESA modes of 640x480 pixels or more. Without VESA, the
  screen has 320x200 pixels, and that is too small for the windows.
- A mouse driver, for example CuteMouse
- A network card with a packet driver
- DOS 5 or later

## Start

1. Load the mouse driver and the packet driver of your network card.
2. Start `solidvnc.exe`, `svncmgr.exe` or `svnccli.exe`.
3. At the first connection, move the mouse or push keys until the bar is
   full. The program uses this for the encryption.

| Program | Function |
| --- | --- |
| `solidvnc.exe` | The quick launcher and the viewer |
| `svncmgr.exe` | The connection manager |
| `svnccli.exe` | The command-line viewer |

## Network

The program gets its address with DHCP. This can need some seconds. To use a
constant address, make the file `WATTCP.CFG` in the directory of the program:

```
my_ip = 192.0.2.20
netmask = 255.255.255.0
gateway = 192.0.2.1
nameserver = 192.0.2.1
```

If there is no packet driver, the program tells you when you connect.

## Files

The settings are in the directory `SETTINGS` next to the program. DOS keeps
only the first 8 characters of a name. For example, `computers.txt` is
`COMPUTER.TXT`.

| File | Contents |
| --- | --- |
| `COMPUTER.TXT` | The saved computers |
| `RANDOM.DAT` | A secret value for the encryption. Do not copy it to a second computer. |

[Settings and files](files.md) tells about the other files. A connection file
can end with `.sol` or `.solidvnc`.

## Fonts

The program has a simple font. For smooth text, put TrueType files (`.ttf`)
of Arial or Liberation Sans in the directory `FONTS` next to the program. The
program also uses the fonts of Windows in `C:\WINDOWS\FONTS`.

## Environment variables

| Variable | Example | Function |
| --- | --- | --- |
| `WINPORT_SCREEN` | `800x600` | The video mode |
| `SOLIDVNC_CONFIG_DIR` | `D:\VNC` | The directory for the settings |

## Limits

- We tested the program only in the emulator DOSBox-X, and not on a real
  computer.
- There is no clipboard between DOS programs. Text from the remote computer
  goes only to the windows of SolidVNC.
- On a slow 486, the first full picture needs some seconds. Select a smaller
  remote screen, or the scaling `actual`.
