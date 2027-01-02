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
| Windows 2000 and XP | `winxp` | `win2k-xp` |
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
