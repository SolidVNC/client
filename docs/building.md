# Build the SolidVNC client

## What you must have

- CMake 3.24 or later, and Ninja
- A compiler for C++20: clang 16, GCC 12, Visual Studio 2022, or later
- Git. CMake uses it to get the [dependencies](dependencies.md).

The program with windows also needs:

- clang, on Linux, or [clang-retro](https://clang-retro.github.io/), for
  Windows, macOS and DOS
- `make`, `llvm-rc` and Python 3
- The header files of X11, on Linux

On Ubuntu:

```sh
sudo apt-get install cmake ninja-build clang llvm make python3 git libx11-dev
```

## Build on Linux

```sh
CC=clang CXX=clang++ cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
build/src/gui/solidvnc
```

The first build also compiles the MFC library.

## Build for Windows, macOS and DOS

1. Install clang-retro with the sysroot of the system:

   ```sh
   curl -fsSL https://clang-retro.github.io/install.sh | sh -s -- win-vista-x64
   ```

2. Build with the toolchain file:

   ```sh
   cmake -B build-win7 -G Ninja -DCMAKE_BUILD_TYPE=Release \
     -DCMAKE_TOOLCHAIN_FILE=cmake/clang-retro.cmake -DCLANG_RETRO_TARGET=win7-x64
   cmake --build build-win7
   ```

| System | Target | Sysroot |
| --- | --- | --- |
| Windows 95, 98 and ME | `win95` | `win9x-msvcrt` |
| Windows 2000 (without RDP) and XP | `winxp` | `win2k-xp` |
| 64-bit Windows 7 to 11 | `win7-x64` | `win-vista-x64` |
| macOS 11 and later, Apple processors | `macos11-arm64` | `macos11` |
| macOS 11 and later, Intel processors | `macos11-x86_64` | `macos11` |
| DOS, 32-bit | `dos32` | `dos` |

The program for Windows 95 does not use Unicode functions. The program for
all other systems uses them.

On DOS, the programs are `solidvnc.exe`, `svncmgr.exe` and `svnccli.exe`.
Refer to [DOS](dos.md).

## Build for old Macs

Use the toolchain file `cmake/old-mac.cmake`. The
[core](https://github.com/solidvnc/core/blob/main/docs/building.md#build-for-old-macs)
lists the targets, and tells how to install the sysroots and the linker:

```sh
cmake -B build-ppc -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/old-mac.cmake -DCLANG_RETRO_TARGET=powerpc-apple-macos9
cmake --build build-ppc
```

The classic Mac OS has no command line, thus there is no `solidvnc-cli`.

## Build with FreeRDP

All programs can connect to Windows Remote Desktop with the RDP client of the
core. With FreeRDP 3, they also have the sound, the clipboard and a new size
of the remote screen. Linux and macOS have a package for it. The program then
needs that package:

```sh
sudo apt-get install freerdp3-dev  # Ubuntu 24.04 and later
brew install freerdp               # macOS, without the program with windows
cmake -B build -G Ninja -DSOLIDVNC_RDP=ON
```

For a program that contains FreeRDP, build FreeRDP one time for each target.
The targets are `linux`, `winxp`, `win7-x64`, `macos11-arm64` and
`macos11-x86_64`. The [core](https://github.com/solidvnc/core) has the script:

```sh
../core/third_party/freerdp/build.sh win7-x64 "$HOME/freerdp-win7"
cmake -B build-win7 -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/clang-retro.cmake -DCLANG_RETRO_TARGET=win7-x64 \
  -DSOLIDVNC_RDP=ON -DSOLIDVNC_FREERDP_ROOT="$HOME/freerdp-win7"
```

Use the commit of the core that `cmake/dependencies.cmake` gives.

The program for macOS with windows needs two steps, because only a Mac can
build FreeRDP for macOS. First, build the RDP library on a Mac:

```sh
../core/third_party/freerdp/build.sh macos11-arm64 "$HOME/freerdp-mac"
cmake -B build-rdp -G Ninja -DCMAKE_BUILD_TYPE=Release -DSOLIDVNC_GUI=OFF \
  -DSOLIDVNC_RDP=ON -DSOLIDVNC_RDP_SHARED=ON \
  -DSOLIDVNC_FREERDP_ROOT="$HOME/freerdp-mac" \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build-rdp --target solidvnc_client_rdp
```

Then build the programs with clang-retro, and add the library:

```sh
cmake -B build-mac -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/clang-retro.cmake -DCLANG_RETRO_TARGET=macos11-arm64 \
  -DSOLIDVNC_RDP=ON -DSOLIDVNC_RDP_LIBRARY="$PWD/libsolidvnc-rdp.dylib"
```

## Build without windows

Visual Studio, GCC and the clang of Apple can build `solidvnc-cli` and the
tests, but not the program with windows. Set `SOLIDVNC_GUI` to `OFF`:

```sh
cmake -B build -DSOLIDVNC_GUI=OFF
cmake --build build
```

## Options

| Option | Default | Function |
| --- | --- | --- |
| `SOLIDVNC_GUI` | on | Build the program with windows |
| `SOLIDVNC_RDP` | off | Use FreeRDP for Windows Remote Desktop |
| `SOLIDVNC_FREERDP_ROOT` | empty | The directory of FreeRDP, if it is not in the system |
| `SOLIDVNC_RDP_SHARED` | on with windows on Linux and macOS | Put RDP in a library of its own |
| `SOLIDVNC_RDP_LIBRARY` | empty | The RDP library for macOS, from a Mac |
| `SOLIDVNC_TESTS` | on | Build the tests |
| `SOLIDVNC_BENCH` | off | Build the benchmarks |
| `SOLIDVNC_SANITIZE` | empty | Compile with sanitizers, for example `address,undefined` |
| `SOLIDVNC_WERROR` | off | Stop when the compiler gives a warning |
| `SOLIDVNC_MFC_BUILD` | `mfc` in the build directory | The directory for the MFC library |

## Keep the MFC library

The MFC library needs more time to compile than the client. To use one
library for more than one build directory, set `SOLIDVNC_MFC_BUILD` to a
directory that you keep. Use one directory for each target. The file `key`
in the directory tells which source, patches and compiler made the library.
CMake makes a new library when the key is not correct.
