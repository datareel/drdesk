@echo off
rem Builds output\drdesk-<version>-windows_setup.exe from a DRDesk stage
rem folder (cmake --install, see README.md), vc_redist.x64.exe and the
rem Encrypted Password Database Windows setup (epdb_auth_tool, fcrypt, fdecrypt).
rem Usage: build_installer.bat <stage folder> <vc_redist.x64.exe> <EPDB windows setup.exe>
rem vc_redist.x64.exe is in the Visual Studio folder VC\Redist\MSVC\<version>
if "%~3"=="" (
  echo Usage: %0 stage_folder vc_redist.x64.exe epdb_windows_setup.exe
  exit /b 1
)
if not exist "%~f1\sbrowser\sbrowser.exe" (
  echo %~f1\sbrowser\sbrowser.exe not found: install the Secure Browser build into the stage folder first
  exit /b 1
)
if not exist "%~f3" (
  echo %~f3 not found: the Encrypted Password Database Windows setup
  exit /b 1
)
cd /d %~dp0
"C:\Program Files (x86)\Inno Setup 6\ISCC.exe" "/DStageDir=%~f1" "/DRedist=%~f2" "/DEpdbSetup=%~f3" drdesk.iss
