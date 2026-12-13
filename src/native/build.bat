@echo off
setlocal
set PATH=C:\msys64\mingw64\bin;%PATH%
set GPP=C:\msys64\mingw64\bin\g++.exe
set OUTDIR=%~dp0..\..\app
if not exist "%OUTDIR%" mkdir "%OUTDIR%"

"%GPP%" ^
  -std=c++17 -Os -s -Wall -Wextra ^
  -fno-exceptions -fno-rtti ^
  -ffunction-sections -fdata-sections -Wl,--gc-sections ^
  -static-libgcc -mwindows -municode ^
  -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 ^
  "%~dp0main.cpp" "%~dp0controller.cpp" "%~dp0uia_helper.cpp" "%~dp0settings.cpp" "%~dp0settings_dlg.cpp" ^
  -o "%OUTDIR%\AutoHideBrowser.exe" ^
  -luser32 -lgdi32 -lshell32 -ldwmapi -lole32 -loleaut32 -luuid -ladvapi32 -lcomctl32

if errorlevel 1 (
  echo Build FAILED!
  exit /b 1
)
echo Build succeeded: "%OUTDIR%\AutoHideBrowser.exe"
endlocal
