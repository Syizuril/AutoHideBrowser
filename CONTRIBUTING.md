# Contributing to AutoHideBrowser

Thank you for your interest in improving **AutoHideBrowser**!

## Prerequisites

- **OS:** Windows 10 or Windows 11 (x64)
- **Compiler:** [MSYS2](https://www.msys2.org/) with the `mingw-w64-x86_64-gcc` toolchain (`C:\msys64\mingw64\bin\g++.exe` and `objdump.exe`)
- **Optional (Extension checks):** Node.js (for `node --check`)

## Project Structure

```text
AutoHideBrowser/
├── app/                         # Compiled standalone executable (AutoHideBrowser.exe)
├── edge-scrollbar-extension/    # Manifest V3 extension for auto-hiding scrollbars
├── src/
│   ├── native/                  # Active C++17 Win32 + COM IUIAutomation source
│   └── AutoHideBrowser/         # Legacy C# .NET 8 prototype (archived)
├── README.md                    # English documentation
├── README.id.md                 # Indonesian documentation
└── run.bat                      # Convenience launcher
```

## Building from Source

Run the build script from the repository root:

```cmd
src\native\build.bat
```

### Build Verification Checklist

Before opening a pull request, verify:

1. **Zero compiler warnings:** `build.bat` compiles with `-Wall -Wextra -fno-exceptions -fno-rtti`. All edits must compile with `0` warnings and `0` errors.
2. **Zero external DLL dependencies:** Confirm that only built-in Windows system DLLs are imported (no `libgcc*`, `libstdc++*`, or `libwinpthread*`):
   ```powershell
   C:\msys64\mingw64\bin\objdump.exe -p app\AutoHideBrowser.exe | Select-String "DLL Name:"
   ```
3. **Extension syntax (if modified):**
   ```powershell
   Get-Content -Raw edge-scrollbar-extension\manifest.json | ConvertFrom-Json
   node --check edge-scrollbar-extension\content.js
   node --check edge-scrollbar-extension\popup.js
   ```
4. **Manual smoke test on Windows:**
   - Top bar reveals on top-edge hover and on `Ctrl+L` / `Alt+D`, and hides smoothly after leaving.
   - Vertical tabs (collapsed mode) reveal on left-edge hover and stay open while expanded.
   - No window wobble, no residual bright corner dots on dark pages, and Windows auto-hide taskbar still pops up when hovering the bottom edge.
   - `Restore Browser Windows` and `Exit` cleanly restore maximized/original window bounds and DWM corner preference.

## Submitting a Pull Request

- Keep changes focused and describe the Windows DPI scaling, Edge version, and monitor setup you tested on.
- Avoid introducing C++ STL headers (`<string>`, `<vector>`, `<iostream>`) or `new`/`delete` in `src/native/` so the binary remains dependency-free and under ~100 KB.
