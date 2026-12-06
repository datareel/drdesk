# Building DataReel Desktop (DRDesk)

This guide builds the drdeskfw library, the sample applications and the
new application template on Linux and Windows. The DataReel Secure
Browser has extra requirements, listed in [its README](../sbrowser/README.md).

## Contents

1. [What you need](#what-you-need)
2. [Getting the sources](#getting-the-sources)
3. [Building on Linux](#building-on-linux)
4. [Building on Windows](#building-on-windows)
5. [Build options](#build-options)
6. [How DataReel is built](#how-datareel-is-built)
7. [Checking the build](#checking-the-build)
8. [Installing](#installing)
9. [Troubleshooting](#troubleshooting)

## What you need

| Item | Version |
| --- | --- |
| wxWidgets | 3.2 or later (3.3.4 is the primary target; Windows builds are tested with 3.2.4) |
| DataReel | 7.0 or later source tree (tested with 7.5, the current release, and 7.4) |
| CMake | 3.16 or later |
| C++ compiler | C++17: GCC 9 or later, Visual Studio 2022 or 2026 |
| Linux packages | GTK 3 and OpenSSL development packages |

echoserv and httpspy use the DataReel 7 `gxSocket` and C++ standard
library threads, so DataReel 6.x is not supported. DataReel 7 always
builds with TLS, so OpenSSL is required on Linux.

Linux packages:

```sh
# RHEL 8, 9, 10 and compatible (wxGTK from EPEL)
sudo dnf install gcc-c++ cmake openssl-devel gtk3-devel wxGTK-devel
# Ubuntu 24.04 and Debian 12
sudo apt install build-essential cmake libssl-dev libgtk-3-dev libwxgtk3.2-dev
```

The distribution's wxWidgets 3.2 package works. To use wxWidgets 3.3.4,
build it from source (below).

## Getting the sources

CMake looks for DataReel in `../datareel`, next to this repository, so
unpack DataReel there or pass `-DDATAREEL_DIR=<path>`.

```sh
wget https://datareel.com/downloads/datareel/datareel-<version>.tar.gz
wget https://datareel.com/downloads/datareel/datareel-<version>.tar.gz.sha256sum
sha256sum -c datareel-<version>.tar.gz.sha256sum
tar xzf datareel-<version>.tar.gz
mv datareel-<version> datareel
git clone git@prod-git:datareel/drdesk drdesk   # DataReel developers; others ask at https://datareel.com/contact.php
```

The resulting layout:

```
work/
  datareel/          DataReel 7 source tree (version.txt, CMakeLists.txt, include/, src/)
  drdesk/            this repository (drdesk)
```

## Building on Linux

```sh
cd drdesk
cmake -S . -B build
cmake --build build -j
```

wxWidgets is found with `wx-config`. To use a wxWidgets build that is not
on the `PATH`, point CMake at its `wx-config`:

```sh
cmake -S . -B build -DwxWidgets_CONFIG_EXECUTABLE=$HOME/3plibs/wx-3.3.4/bin/wx-config
```

To build wxWidgets 3.3.4 from source:

```sh
cd wxWidgets-3.3.4
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$HOME/3plibs/wx-3.3.4 \
  -DwxBUILD_SAMPLES=OFF -DwxBUILD_TESTS=OFF
cmake --build build -j && cmake --install build
```

A shared wxWidgets build needs its library directory on the library path
when the applications run, for example
`export LD_LIBRARY_PATH=$HOME/3plibs/wx-3.3.4/lib64`.

The applications are in `build/<app>/` and the template in
`build/templates/newapp/`.

## Building on Windows

From a Visual Studio x64 developer command prompt, with wxWidgets built
using `nmake -f makefile.vc BUILD=release` (or its CMake build):

```bat
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DwxWidgets_ROOT_DIR=E:\3plibs\wxWidgets-3.3.4 -DDATAREEL_DIR=E:\git\datareel
cmake --build build --config Release
```

Use `-G "Visual Studio 17 2022"` with Visual Studio 2022. The CMake that
comes with Visual Studio works; it is in
`Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin`.

For a static wxWidgets build:

- If wxWidgets was built with the static C runtime (`RUNTIME_LIBS=static`
  with nmake, or `wxBUILD_USE_STATIC_RUNTIME=ON` with CMake), add
  `-DDRDESK_STATIC_RUNTIME=ON`. Otherwise the link fails with LNK2038
  "mismatch detected for 'RuntimeLibrary'".
- Point CMake at the libraries with `-DwxWidgets_LIB_DIR=<wx dir>\lib\vc_x64_lib`.

For example, with a static, static runtime wxWidgets 3.2.4:

```bat
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DDATAREEL_DIR=..\datareel ^
  -DwxWidgets_ROOT_DIR=E:\3plibs\wxWidgets64-3.2.4 ^
  -DwxWidgets_LIB_DIR=E:\3plibs\wxWidgets64-3.2.4\lib\vc_x64_lib ^
  -DDRDESK_STATIC_RUNTIME=ON
cmake --build build --config Release
```

The applications are in `build\<app>\Release\`. Schannel is the TLS
backend by default; `-DDRDESK_USE_OPENSSL=ON` builds DataReel with OpenSSL 3
instead.

## Build options

| Option | Default | Description |
| --- | --- | --- |
| `DATAREEL_DIR` | `../datareel` | Path to the DataReel 7.0 or later source tree |
| `DRDESK_USE_OPENSSL` | `OFF` | Windows: build DataReel with OpenSSL 3 instead of Schannel (Linux always uses OpenSSL) |
| `DRDESK_STATIC_RUNTIME` | `OFF` | MSVC only: use the static C runtime (/MT) to match a static-runtime wxWidgets build |
| `DRDESK_OPTIMIZE` | `ON` | GCC and Clang release builds: link time optimization, and the linker drops unused code and libraries (12 to 38 percent smaller programs). Turn it off to compare or to debug a release build |
| `DRDESK_SHARED_DATAREEL` | `OFF` | Build DataReel as a shared library (`libdatareel.so.7`, `datareel.dll`) so it can be patched without rebuilding the programs. The secure browser needs it. |
| `DRDESK_BUILD_SBROWSER` | `ON` | Build `sbrowser` (only with `DRDESK_SHARED_DATAREEL=ON` and the wxWidgets webview library) |
| `CMAKE_BUILD_TYPE` | `Release` | `Debug` defines `__APP_DEBUG_VERSION__` (single configuration generators) |
| `wxWidgets_CONFIG_EXECUTABLE` | `wx-config` on the `PATH` | Linux: the wxWidgets build to use |
| `wxWidgets_ROOT_DIR`, `wxWidgets_LIB_DIR` | | Windows: the wxWidgets build to use |

CMake is the only build.

## How DataReel is built

`cmake/datareel.cmake` adds the DataReel source tree with
`add_subdirectory()`, so DataReel is built by its own `CMakeLists.txt` and
linked as `DataReel::datareel`. It sets DataReel's options for the GUI
applications:

| DataReel option | Value |
| --- | --- |
| `DATAREEL_GUI` | `WX` (`CONSOLE` for a shared DataReel on Windows) |
| `DATAREEL_NATIVE_TYPES` | `OFF` |
| `DATAREEL_64BIT_DATABASE` | `ON` on 64-bit builds, `OFF` on 32-bit builds |
| `DATAREEL_SSL` | `OPENSSL` on Linux; `SCHANNEL` on Windows, or `OPENSSL` with `DRDESK_USE_OPENSSL=ON` |

The interface target `drdesk_datareel` adds the application level definitions
DataReel does not set itself. DataReel's configuration macros are public,
so the library, drdeskfw and the applications are always compiled with the
same set.

An application that keeps DataReel database files must open them with
the same `DATAREEL_64BIT_DATABASE` setting that wrote them. Decide it once
for a project and do not change it afterwards.

## Checking the build

- `build/mdigrid/mdigrid --test <directory>` renders a printed sample
  document to PNG files and exits with status 0, which checks the grid
  printing without a printer.
- Start echoserv and connect to port 55507, for example with
  `nc localhost 55507`: each line you type is echoed back.
- Start httpspy and open `http://localhost:2073/` in a browser: the
  request appears in the window as text and as a hex dump.
- The secure browser: `build/sbrowser/bin/sbpolicy_test`, or
  `cmake --build build --target sbrowser_check`.

## Installing

`cmake --install build --prefix <dir>` installs each application into
its own folder, `<dir>/<name>` (`<dir>/drskel/drskel`, with its splash
bitmap in `<dir>/drskel/bitmaps`). The secure browser installs into
`<dir>/sbrowser` (see its README for the ownership it needs). The Linux
RPMs install the Secure Browser in `/opt/drdesk/sbrowser` (see
`packaging/linux/README.md`).

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| "DataReel not found in DATAREEL_DIR" | Unpack DataReel next to this repository as `datareel`, or pass `-DDATAREEL_DIR=<path>` |
| "DataReel 7.0 or later is required" | `DATAREEL_DIR` points at a DataReel 6.x tree; use DataReel 7 |
| CMake cannot find wxWidgets on Linux | Install the wxGTK development package, or pass `-DwxWidgets_CONFIG_EXECUTABLE` |
| LNK2038 "mismatch detected for 'RuntimeLibrary'" | wxWidgets uses the static C runtime: add `-DDRDESK_STATIC_RUNTIME=ON` |
| An application does not start: missing `libwx_*.so` | Put the wxWidgets library directory on `LD_LIBRARY_PATH` |
| The secure browser is not built | Add `-DDRDESK_SHARED_DATAREEL=ON` and install the wxWidgets webview and WebKitGTK development packages |
| "You must define a target platform" | A file was compiled without the `drdesk_datareel` target; link it with `drdesk_add_app()` |
