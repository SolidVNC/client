# Install the SolidVNC client

There is no release yet. When there is one, its files will be on the
[releases page](https://github.com/SolidVNC/client/releases).

Each package installs the two programs with windows and `solidvnc-cli`.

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

There is no installer for DOS. [How to use it on DOS](dos.md) tells how to
build and start the programs.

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
