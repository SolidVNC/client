# Make the packages

CI makes all packages, installs each one, and operates the installed
programs. `CMakeLists.txt` is the only place for the version number.

| Package | Made with | On |
| --- | --- | --- |
| `.deb`, `.rpm`, `.tar.gz` | `cmake/packaging.cmake` and CPack | Linux |
| Windows installer | `packaging/windows/build.sh` and NSIS | Linux |
| macOS disk image | `packaging/macos/build.sh` | macOS |
| Mac OS X disk image | `packaging/macos/build.sh` | macOS |
| MacBinary file | `packaging/macos-classic/build.py` | Linux |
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

## Mac OS X 10.4 to macOS 10.15

The same script makes the disk image for the older systems. The directory
`programs` then has one directory for each processor and `third-party.txt`:

```sh
python3 -m pip install dmgbuild pillow
packaging/macos/build.sh programs SolidVNC-MacOSX.dmg old
```

| Directory | Target | System |
| --- | --- | --- |
| For PowerPC | `powerpc-apple-macosx10.4` | Mac OS X 10.4 and 10.5 |
| For 32-bit Intel | `i386-apple-macosx10.4` | Mac OS X 10.4 to 10.12 |
| For 64-bit Intel | `macos11-x86_64`, with `-DCLANG_RETRO_FLAGS=-mmacos-version-min=10.13` | macOS 10.13 to 10.15 |

`packaging/macosx/make_icon.py` makes the icon in the old format.
`packaging/macosx/old_finder.py` adds the records for the picture that the
Finder of Mac OS X 10.4 and 10.5 reads. These programs have no signature.

## Classic Mac OS

The MacBinary file is one program for the 68k and PowerPC processors. Give the
directory of clang-retro, and the directories with `solidvnc-manager.bin`:

```sh
python3 -m pip install pillow
packaging/macos-classic/build.py --toolchain ~/.local/opt/clang-retro \
  build-68k/src/gui build-ppc/src/gui SolidVNC-Classic-Mac.bin
```

The second directory also needs `third-party.txt` from its build directory.
The script adds the icon, the version, the memory sizes and the license texts.
The creator code is `SVnc`.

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
