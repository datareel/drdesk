# Building and packaging DR Desktop 2

Follow the rules in `AGENTS.md`: a person approves every command that
changes something (section 0), and a failed check stops the work
(section 1). The full guide is `docs/building.md`.

## What you need

| Item | Version |
| --- | --- |
| wxWidgets | 3.2 or later (3.3.4 is the primary target); the Secure Browser needs the webview library |
| DataReel | 7.0 or later source tree; 7.5.2 or later on Windows with MSVC |
| CMake | 3.16 or later |
| Compiler | C++17: GCC 9 or later, Visual Studio 2022 or 2026 |
| Linux | GTK 3, OpenSSL, WebKitGTK 4.1, p11-kit, libfido2 and libpsl development packages |
| Windows | The Microsoft.Web.WebView2 SDK (NuGet), wxWidgets built with `wxUSE_WEBVIEW_EDGE=1` |

```sh
# RHEL 9, 10 and compatible (EPEL for wxGTK and, on RHEL 10, WebKitGTK)
sudo dnf install gcc-c++ cmake openssl-devel wxGTK-devel webkit2gtk4.1-devel \
  p11-kit-devel libfido2-devel libpsl-devel
# Ubuntu 24.04 and Debian 12
sudo apt install build-essential cmake libssl-dev libwxgtk3.2-dev \
  libwxgtk-webview3.2-dev libwebkit2gtk-4.1-dev libp11-kit-dev libfido2-dev libpsl-dev
```

## Get the sources

```sh
wget https://datareel.com/downloads/datareel/datareel-<version>.tar.gz
wget https://datareel.com/downloads/datareel/datareel-<version>.tar.gz.sha256sum
sha256sum -c datareel-<version>.tar.gz.sha256sum     # stop if it fails
tar xzf datareel-<version>.tar.gz && mv datareel-<version> datareel
git clone https://github.com/datareel/drdesk.git drdesk
```

CMake looks for DataReel in `../datareel`; otherwise pass
`-DDATAREEL_DIR=<path>`.

## Build and test on Linux

```sh
cd drdesk
cmake -S . -B build -DDRDESK_SHARED_DATAREEL=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
mkdir -p /tmp/sbtest && build/sbrowser/bin/sbpolicy_test /tmp/sbtest
```

The last line must end with `0 failed`. The Secure Browser and
everything it needs are in `build/sbrowser/bin`, with the manifest the
build writes. Start it with `build/sbrowser/bin/sbrowser` (the guard),
never `sbrowser-app`.

## Build and test on Windows

From a Visual Studio x64 developer command prompt:

```bat
cmake -S . -B build-sbrowser -G "Visual Studio 18 2026" -A x64 -DDATAREEL_DIR=..\datareel ^
  -DwxWidgets_ROOT_DIR=%WX% -DDRDESK_SHARED_DATAREEL=ON -DSB_WEBVIEW2_INCLUDE=%WV2%
cmake --build build-sbrowser --config Release
mkdir %TEMP%\sbtest
build-sbrowser\sbrowser\bin\Release\sbpolicy_test.exe %TEMP%\sbtest
```

Use `-G "Visual Studio 17 2022"` with Visual Studio 2022. A static
runtime wxWidgets build needs `-DDRDESK_STATIC_RUNTIME=ON`.

## Build options

| Option | Default | Use |
| --- | --- | --- |
| `DATAREEL_DIR` | `../datareel` | The DataReel 7 source tree |
| `DRDESK_SHARED_DATAREEL` | `OFF` | DataReel as a shared library; the Secure Browser needs `ON` |
| `DRDESK_BUILD_SBROWSER` | `ON` | Build the Secure Browser (with the shared DataReel and the webview library) |
| `DRDESK_USE_OPENSSL` | `OFF` | Windows: OpenSSL 3 instead of Schannel |
| `DRDESK_STATIC_RUNTIME` | `OFF` | MSVC: the static C runtime, to match wxWidgets |
| `DRDESK_OPTIMIZE` | `ON` | GCC and Clang: link time optimization |

DataReel is built with `DATAREEL_NATIVE_TYPES=OFF` and
`DATAREEL_64BIT_DATABASE` on 64-bit builds. An application that keeps
DataReel files must keep that setting (`AGENTS.md`, rule 4).

## Packages

- **RHEL RPMs:** `packaging/linux/make_linux_rpms.sh 10` (or `8`, `9`, or
  none for all) builds in Rocky Linux containers with podman, without
  root, then `packaging/linux/container_test_rpm.sh` installs each RPM
  in a clean container and checks `rpm -V`, the manifest, the libraries
  and `sbpolicy_test`. The version and release are in
  `packaging/linux/rpm/drdesk.spec`; raise the release for every new
  build so `dnf upgrade` takes it. `packaging/linux/README.md` has the
  details.
- **Windows setup:** `packaging/windows/build_installer.bat` with Inno
  Setup 6, from a staged `cmake --install` (`packaging/windows/README.md`).
  It bundles the Visual C++ runtime and the Encrypted Password Database
  setup. Keep the `AppId` in `drdesk.iss`.
- Publish a `.sha256sum` with every file.

## Version numbers

The version is in `CMakeLists.txt` (`project(drdesk VERSION ...)`),
`packaging/linux/rpm/drdesk.spec` (`Version`, `Release` and
`%changelog`) and `packaging/windows/drdesk.iss` (`AppVersion`). Change
all three together, with a `CHANGELOG.md` section.
