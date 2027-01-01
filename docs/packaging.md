# Make the packages

CI makes all packages, installs each one, and operates the installed
programs. `CMakeLists.txt` is the only place for the version number.

| Package | Made with | On |
| --- | --- | --- |
| `.deb`, `.rpm`, `.tar.gz` | `cmake/packaging.cmake` and CPack | Linux |
| Windows installer | `packaging/windows/build.sh` and NSIS | Linux |
| macOS disk image | `packaging/macos/build.sh` | macOS |
| DOS archive | `packaging/dos/build.sh` | Linux |

Each package has the license, and the file `third-party.txt`.
`cmake/notices.cmake` makes that file from the licenses of the dependencies.

## Linux

```sh
cd build
cpack
```

CI builds these packages on Debian 12. A program needs the C library of its
build system or a later one, thus do not use a new system for a release. The
packages contain [FreeRDP](building.md#build-with-freerdp), because Debian 12 and
Ubuntu 22.04 do not have version 3.

## Windows

The installer contains the `win95`, `winxp` and `win7-x64` builds. Put the
programs in one directory:

```
programs/third-party.txt
programs/win95/solidvnc.exe, solidvnc-manager.exe, solidvnc-cli.exe
programs/winxp/...
programs/win7-x64/...
```

```sh
sudo apt-get install nsis
packaging/windows/build.sh programs SolidVNC-Setup.exe
```

| System | Build |
| --- | --- |
| Windows 95, 98, ME, NT 4 and 2000 | `win95` |
| Windows XP and Vista, and all 32-bit versions | `winxp` |
| 64-bit Windows 7 and later | `win7-x64` |
| Windows 10 on an ARM processor | `winxp` |

The installer itself is an ANSI program, because a Unicode installer does
not start on Windows 95.

## macOS

The directory `programs` has `macos11-arm64`, `macos11-x86_64` and
`third-party.txt`. The first two also have the
[RDP library](building.md#build-with-freerdp) for the processor:

```sh
python3 -m pip install dmgbuild
packaging/macos/build.sh programs SolidVNC.dmg
```

`packaging/macos/disk_image.py` has the positions of the icons. The picture
`background.png` comes from the
[brand repository](https://github.com/SolidVNC/brand/tree/main/installers/macos).
Change it there, and then copy it.

## DOS

The archive also has the license texts of the parts that come from
clang-retro. Give the directory of clang-retro to the script:

```sh
packaging/dos/build.sh build ~/.local/opt/clang-retro SolidVNC-DOS.zip
```

## Sign the packages

The scripts sign the files when these variables have a value. Without a
certificate, Windows and macOS show a warning about the download.

| Variable | System | Value |
| --- | --- | --- |
| `SIGN_COMMAND` | Windows | A command that signs the file at the end of its command line |
| `SIGN_IDENTITY` | macOS | The name of the Developer ID certificate in the keychain |
| `NOTARY_PROFILE` | macOS | The keychain profile for `notarytool` |

Never put a key or a password in this repository. CI must get them from the
secrets of a protected environment.

## The latest build

After a merge to `main`, CI replaces the files of the release `latest`. The
[shared action](https://github.com/SolidVNC/.github/blob/main/docs/latest-builds.md)
removes the version from the file names, thus the links stay the same.

## Make a release

1. Set the version in `CMakeLists.txt`, and merge the change.
2. Add the tag `v` and the version to that commit, for example `v0.1.0`.
3. CI makes a draft release with the packages and `SHA256SUMS`.
4. Examine the draft on GitHub, and publish it.
