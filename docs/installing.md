# Install the SolidVNC client

There is no finished release yet. CI makes the
[latest build](https://github.com/SolidVNC/client/releases/tag/latest) after
each change, and these links always get the newest files:

| System | File |
| --- | --- |
| Windows 95 to 11 | [SolidVNC-Setup.exe](https://github.com/SolidVNC/client/releases/download/latest/SolidVNC-Setup.exe) |
| macOS 11 and later | [SolidVNC.dmg](https://github.com/SolidVNC/client/releases/download/latest/SolidVNC.dmg) |
| Mac OS X 10.4 to macOS 10.15 | [SolidVNC-MacOSX.dmg](https://github.com/SolidVNC/client/releases/download/latest/SolidVNC-MacOSX.dmg) |
| System 7 to Mac OS 9 | [SolidVNC-Classic-Mac.bin](https://github.com/SolidVNC/client/releases/download/latest/SolidVNC-Classic-Mac.bin) |
| Debian and Ubuntu | [Intel and AMD](https://github.com/SolidVNC/client/releases/download/latest/solidvnc_amd64.deb), [ARM](https://github.com/SolidVNC/client/releases/download/latest/solidvnc_arm64.deb) |
| Fedora and openSUSE | [Intel and AMD](https://github.com/SolidVNC/client/releases/download/latest/solidvnc.x86_64.rpm), [ARM](https://github.com/SolidVNC/client/releases/download/latest/solidvnc.aarch64.rpm) |
| Other Linux systems | [Intel and AMD](https://github.com/SolidVNC/client/releases/download/latest/solidvnc-linux-x86_64.tar.gz), [ARM](https://github.com/SolidVNC/client/releases/download/latest/solidvnc-linux-aarch64.tar.gz) |
| DOS | [SolidVNC-DOS.zip](https://github.com/SolidVNC/client/releases/download/latest/SolidVNC-DOS.zip) |

The names of these files do not contain the version. The files have no
signature yet, thus Windows and macOS show a warning. To install a newer build
of the same version on Debian or Ubuntu, add `--reinstall` to the command.

Each package installs the two programs with windows and `solidvnc-cli`.

To lock the settings on many computers, refer to
[Settings of an administrator](policy.md).

## Windows

`SolidVNC-VERSION-Setup.exe` is for all versions from Windows 95 to
Windows 11. It selects the correct programs for your computer.

1. Open the file.
2. Push **Install**.
3. Push **Finish**. The connection manager opens.

The Start menu has **SolidVNC** and **SolidVNC Quick Launcher**. These also
open SolidVNC:

- A double click on a [connection file](files.md#connection-files) connects.
- A double click on a [recording](windows.md#recordings) plays it.
- A [link](files.md#links) that starts with `vnc://`, `rdp://` or `ica://`
  connects after a question.

To install without questions, for example on many computers, use `/S`. To
select a directory, use `/D=` as the last parameter:

```bat
SolidVNC-0.1.0-Setup.exe /S /D=C:\Programs\SolidVNC
```

## macOS

`SolidVNC-VERSION.dmg` is for macOS 11 and later, on Apple and Intel
processors.

1. Open the file.
2. Move **SolidVNC** and **SolidVNC Quick Launcher** to **Applications**.

macOS can ask if SolidVNC may find devices on your local network. Permit it,
or SolidVNC cannot connect to the computers near you.

### Mac OS X 10.4 to macOS 10.15

`SolidVNC-VERSION-MacOSX.dmg` is for the older systems, on PowerPC and Intel
processors. Use it as the disk image for macOS 11.

We tested only the 64-bit part, which operates on macOS 10.13 and later. The
parts for PowerPC and 32-bit Intel processors have no test on a Mac yet.

### Classic Mac OS

`SolidVNC-VERSION-Classic-Mac.bin` is for System 7 to Mac OS 9.
[How to use it on the classic Mac OS](classic-mac.md) tells how to install it.

## Linux

| System | Command |
| --- | --- |
| Debian 12, Ubuntu 22.04, or later | `sudo apt install ./solidvnc_VERSION_amd64.deb` |
| Fedora | `sudo dnf install ./solidvnc-VERSION.x86_64.rpm` |
| openSUSE | `sudo zypper install ./solidvnc-VERSION.x86_64.rpm` |
| Other systems | Extract `solidvnc-VERSION-linux-x86_64.tar.gz` |

There are also packages for 64-bit ARM processors. The programs use X11. On
a desktop with Wayland, they use Xwayland.

## DOS

There is no installer for DOS. Extract `SolidVNC-VERSION-DOS.zip` to a
directory. [How to use it on DOS](dos.md) tells how to start the programs.

## Examine a download

`SHA256SUMS` has the checksum of each file. With the
[GitHub CLI](https://cli.github.com), you can also make sure that GitHub
made the file from our source:

```sh
gh attestation verify SolidVNC-VERSION-Setup.exe --repo SolidVNC/client
```

## Remove SolidVNC

Use **Apps** in the Windows settings, the Trash on macOS, or the package
program on Linux. Your settings and saved computers stay.
[Settings and files](files.md) tells where they are.
