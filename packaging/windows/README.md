# DataReel Desktop (DRDesk) Windows setup

`drdesk.iss` (Inno Setup 6) makes `output\drdesk-<version>-windows_setup.exe`
for 64-bit Windows 10 (1903 or later) and Windows 11. It installs into
`Program Files\DataReel\DataReel Desktop`:

- `sbrowser\`: the DataReel Secure Browser, exactly as `cmake --install`
  wrote it, with its manifest (the guard checks every file against it)
- `docs\`: README, CHANGELOG and the Secure Browser README and security design

The Secure Browser's password database and encrypted profiles use
`epdb_auth_tool.exe`, `fcrypt.exe` and `fdecrypt.exe`, and it runs them only
from `Program Files\DataReel\Encrypted Password Database` (or
`Program Files\DataReel\fcrypt`). The setup carries the Encrypted
Password Database Windows setup, which installs all three (it bundles
the fcrypt release), and runs it silently when "Install or update the
Encrypted Password Database and fcrypt" is checked (the default). EPDB
keeps its own install, upgrades and uninstaller.

It adds Start menu entries for the Secure Browser and its help, installs the Visual C++ runtime if it is missing, and has an
uninstaller. The Secure Browser's sites and settings in
`%APPDATA%\sbrowser` are never touched.

## Build

From a Visual Studio x64 developer command prompt in the drdesk folder,
with wxWidgets 3.3.4 built with `wxUSE_WEBVIEW_EDGE=1`, the
Microsoft.Web.WebView2 NuGet package and a DataReel 7 source tree (see
`docs/building.md` and `sbrowser/README.md`). Only the Secure Browser is
shipped (DataReel as a DLL next to it); the sample applications are not.

```bat
set WX=E:\3plibs\wxWidgets-3.3.4
set WV2=C:\path\to\Microsoft.Web.WebView2\build\native\include
set STAGE=%CD%\release\stage

rem The Secure Browser (DataReel as datareel.dll next to it)
cmake -S . -B build-sbrowser -G "Visual Studio 18 2026" -A x64 -DDATAREEL_DIR=..\datareel ^
  -DwxWidgets_ROOT_DIR=%WX% -DDRDESK_SHARED_DATAREEL=ON -DSB_WEBVIEW2_INCLUDE=%WV2%
cmake --build build-sbrowser --config Release
build-sbrowser\sbrowser\bin\Release\sbpolicy_test.exe
cmake --install build-sbrowser\sbrowser --config Release --prefix %STAGE%

rem The setup
packaging\windows\build_installer.bat %STAGE% "<Visual Studio>\VC\Redist\MSVC\<version>\vc_redist.x64.exe" ^
  encrypted_password_database_2026_108_windows_setup.exe
```

Use `-G "Visual Studio 17 2022"` with Visual Studio 2022. Check that
`%STAGE%\sbrowser` has `WebView2Loader.dll` and `sbrowser.manifest`
before making the setup. Keep the `AppId` in `drdesk.iss` for every
release so a new setup upgrades the installed one.
