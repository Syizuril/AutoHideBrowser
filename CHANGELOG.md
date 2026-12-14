# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.0.0] - 2026-12-13

### Added
- **Native C++17 Win32 Tray Application** (`app/AutoHideBrowser.exe`, ~45.5 KB standalone binary, ~2.5–3.6 MB private RAM, 0% idle CPU) with zero external runtime or MinGW DLL dependencies.
- **Non-Fullscreen Auto-Hide Chrome**: Smoothly slides Microsoft Edge's top bar (address bar + Minimize/Maximize/Close buttons) and Vertical Tabs sidebar off-screen and reveals them on edge hover or keyboard focus (`Ctrl+L`, `Alt+D`, `Ctrl+T`, menus, extension popups).
- **Event-Driven UI Automation**:
  - `SetWinEventHook` (`EVENT_SYSTEM_FOREGROUND` & debounced `EVENT_OBJECT_FOCUS`) pauses the background timer when Edge is not focused and wakes immediately on focus/window switch.
  - Geometry-pruned `IUIAutomation` DFS (up to depth 24, max 300 nodes, skipping `Document` DOM subtrees) measures top, left, right, and bottom browser chrome on demand.
- **Border & Rounded-Corner Polish**:
  - Sets `DWMWA_WINDOW_CORNER_PREFERENCE = DWMWCP_DONOTROUND` while managed (restored on exit/restore).
  - Symmetric `3.5 DIP` corner trim across all four edges eliminates residual bright corner pixels on dark pages without cropping top website headers, paired with a dedicated **Trim Top Rounded Corners** toggle.
  - Stabilized DWM extended-frame capture (`TryCaptureStableDwmMargins`) and `SWP_NOSENDCHANGING` resize handling prevent wobble and `SM_CYMAXTRACK` clamping.
- **Dynamic Auto-Hide Taskbar Compatibility**: Retracts the bottom edge briefly when the cursor approaches an auto-hidden Windows taskbar or when `Shell_TrayWnd` is foreground.
- **Multi-Monitor Support**: Clips off-screen overhang with `SetWindowRgn` when multiple monitors are connected.
- **Companion Manifest V3 Scrollbar Extension** (`edge-scrollbar-extension/`): Auto-hides both native and custom CSS scrollbars with zero layout shift, revealing them on `scroll`/`wheel` or cursor proximity to page/container edges.
- **Settings UI & Tray Controls**: Native Win32 Settings dialog persisted to `%AppData%\AutoHideBrowser\settings.ini`, global toggle hotkey (`Ctrl+Alt+H`), `Start with Windows` registry toggle, `Re-detect Bar Sizes`, and `Restore Browser Windows`.
