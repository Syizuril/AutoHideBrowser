<div align="center">

# AutoHideBrowser

**Ultra-lightweight Windows utility + extension to auto-hide Microsoft Edge's address bar, window controls, vertical tabs, edge borders, rounded corners, and scrollbars — without `F11` fullscreen.**

[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011-0078D4?style=flat-square&logo=windows)](https://github.com/Syizuril/AutoHideBrowser)
[![Language](https://img.shields.io/badge/Written%20in-C%2B%2B17%20Win32-00599C?style=flat-square&logo=cplusplus)](src/native/)
[![Binary Size](https://img.shields.io/badge/Binary%20Size-~45.5%20KB-2EA44F?style=flat-square)](app/AutoHideBrowser.exe)
[![Memory](https://img.shields.io/badge/Private%20RAM-~2.5%E2%80%933.6%20MB-2EA44F?style=flat-square)](#resource-footprint)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow?style=flat-square)](LICENSE)

[English](README.md) | [Bahasa Indonesia](README.id.md)

</div>

---

## Why AutoHideBrowser?

Unlike macOS Safari or Firefox-based browsers with Compact Mode (such as Zen Browser), **Microsoft Edge on Windows** does not have a native auto-hide mode for its top toolbar and window controls (`Minimize / Maximize / Close`) — and even Edge's `F11` fullscreen mode hides the Windows Taskbar and does not drop down a full interactive address bar on hover.

**AutoHideBrowser** gives you a clean, distraction-free, edge-to-edge browser canvas in normal maximized windows while keeping your Windows Taskbar and hover workflows intact:

- **No `F11` Fullscreen Flicker:** Works in normal borderless/repositioned window mode.
- **Zero External Runtime:** Pure native C++17 Win32 + COM `IUIAutomation` (~45.5 KB single `.exe`), linking only against built-in Windows system DLLs.
- **Event-Driven & Idle-Silent:** Uses `SetWinEventHook` (`EVENT_SYSTEM_FOREGROUND` and debounced `EVENT_OBJECT_FOCUS`) instead of polling the DOM, dropping to `0%` CPU whenever another app is in front.

---

## Features

- **Auto-Hide Top Bar:** Smoothly slides Edge's address bar, horizontal tabs (if enabled), and **Minimize / Maximize / Close** buttons off-screen, revealing them when your cursor touches the top screen edge (`Y = 0`) or when you press `Ctrl+L`, `Alt+D`, `F6`, or `Ctrl+T`.
- **Auto-Hide Vertical Tabs:** Slides Edge's Vertical Tabs sidebar off-screen to the left and reveals it on left-edge hover, keeping a generous expanded zone (`280px` default) so tabs stay open while you navigate them.
- **Focus & Popup Aware:** Never collapses while typing in the omnibox, navigating toolbar menus (`...`), or interacting with extension/bookmark popups; pauses transitions while holding a mouse button (tab dragging or text selection).
- **Border & Rounded-Corner Polish:**
  - Disables Windows 11 DWM rounded window corners (`DWMWCP_DONOTROUND`) while managed and restores defaults on exit.
  - Trims Edge's forced viewport rounded corners symmetrically (`3.5 DIP` auto DPI-scaled by default) so there are **no bright corner dots on dark websites** and **no cropped top headers** (with a dedicated **Trim Top Rounded Corners** toggle if you want `0px` top trim).
- **Auto-Hide Taskbar Compatible:** When the Windows Taskbar is set to auto-hide, Edge's bottom edge automatically retracts whenever your cursor approaches the bottom edge (`8px` default) so the Taskbar pops up normally.
- **Multi-Monitor Safe:** Uses `SetWindowRgn` clipping on multi-monitor setups so off-screen chrome never bleeds onto adjacent displays.
- **Auto-Hide Scrollbars:** Companion Manifest V3 extension (`edge-scrollbar-extension/`) hides both native and custom CSS scrollbars with zero layout shift, revealing them only when scrolling (`scroll` / `wheel`) or hovering near page/container edges.

---

## Resource Footprint

Measured on Windows 11 (x64) comparing the initial `.NET 8 + WinForms + WPF` prototype against the native C++17 Win32 release:

| Metric | Legacy C# (.NET 8 + WPF) | Native C++17 Win32 |
|---|---|---|
| **Private Memory** | `106.73 MB` | **`2.47 – 3.63 MB`** |
| **Working Set RAM** | `162.12 MB` | **`12.74 – 22.26 MB`** |
| **CPU (Idle / Background)** | Continuous `140ms` UIA polling | **`0.00%`** (timer stopped when Edge inactive) |
| **Executable Size** | `.exe` + `.dll` + `.NET 8` runtime | **`45.5 KB`** (`46,592 bytes`, standalone `.exe`) |

---

## Quick Start

1. Download or clone this repository:
   ```cmd
   git clone https://github.com/Syizuril/AutoHideBrowser.git
   ```
2. Run [`app\AutoHideBrowser.exe`](app/AutoHideBrowser.exe) (or double-click [`run.bat`](run.bat)).
3. Maximize your **Microsoft Edge** window (or resize it to cover $\ge 85\%$ of the monitor work area).
4. Move your mouse onto a webpage — the top bar and vertical tabs slide away smoothly.
5. **Reveal & Control:**
   - **Top Bar:** Move cursor to the **top edge** (`Y = 0`), or press `Ctrl+L` / `Alt+D` / `Ctrl+T`.
   - **Vertical Tabs:** Move cursor to the **left edge** (`X = 0`).
   - **Pause / Resume Anywhere:** Press **`Ctrl + Alt + H`**.

---

## Recommended Microsoft Edge Setup

For the cleanest layout alongside **AutoHideBrowser**:

1. Enable **Vertical Tabs** (`Ctrl + Shift + ,` or click the tab actions menu at the top-left → **Turn on vertical tabs**).
2. Click the **Collapse pane** (`|<`) button at the top of the Vertical Tabs sidebar so it shrinks to an icon strip and expands on hover.
3. Open `edge://settings/appearance` and enable **"Hide title bar while in vertical tabs"** so the window controls (`Min / Max / Close`) sit cleanly inline with the address bar.

---

## Auto-Hide Scrollbar Setup

To ensure both standard browser scrollbars and websites with custom CSS scrollbars stay hidden until you scroll or hover:

### Layer 1: Native Windows & Edge Overlay Scrollbars
1. Open **Windows Settings → Accessibility → Visual effects** and toggle **Always show scrollbars** to **Off** *(or right-click the `AutoHideBrowser` tray icon → **Open Windows Scrollbar Settings**)*.
2. In Microsoft Edge, open:
   ```text
   edge://flags/#edge-overlay-scrollbars-win-style
   ```
   Set **Windows style overlay scrollbars** to **Enabled** and click **Restart**.

### Layer 2: Companion `AutoHide Scrollbar` Extension (For Custom-Styled Sites)
Many modern web apps override native scrollbars with custom `::-webkit-scrollbar` or `scrollbar-color` rules. Load the included Manifest V3 extension:

1. Open `edge://extensions` in Microsoft Edge.
2. Enable **Developer mode**.
3. Click **Load unpacked** and select the [`edge-scrollbar-extension`](edge-scrollbar-extension/) folder.
4. Scrollbars across pages and nested scrollable containers are now transparent by default (zero layout shift) and smoothly appear for `1.2s` whenever you scroll (`wheel` / `scroll`) or hover within `20px` of the viewport edge (`18px` for nested containers).
5. Click the **AutoHide Scrollbar** toolbar icon anytime to toggle it globally or per-site.

---

## System Tray & Shortcuts

Right-click the **AutoHideBrowser** icon in the Windows System Tray:

| Menu Item | Action |
|---|---|
| **Active (`Ctrl+Alt+H`)** | Pause or resume auto-hide (also double-click the tray icon) |
| **Auto-Hide Top Bar (Address + Min/Max/Close)** | Toggle top chrome auto-hide |
| **Auto-Hide Left Bar (Vertical Tabs)** | Toggle vertical tabs auto-hide |
| **Hide Right & Bottom Edge Borders** | Push Edge's thin right/bottom frame borders off-screen |
| **Hide Rounded Corners** | Disable DWM window rounding & trim viewport rounded corners |
| **Trim Top Rounded Corners** | Toggle top-edge corner trim (uncheck for `0px` top trim) |
| **Smooth Slide Animation** | Toggle cubic ease-out slide animation |
| **Re-detect Bar Sizes** | Re-measure Edge's toolbar and sidebar dimensions immediately |
| **Settings...** | Open native Settings dialog and inspect live detected chrome sizes |
| **Restore Browser Windows** | Immediately restore all managed windows back to normal |
| **Open Windows Scrollbar Settings** | Jump straight to Windows Visual Effects settings |
| **Start with Windows** | Toggle auto-start via `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` |
| **Exit** | Restore all browser windows cleanly and quit |

---

## Configuration (`settings.ini`)

Settings are saved automatically to `%AppData%\AutoHideBrowser\settings.ini` (`[Settings]` section):

| Key | Default | Range / Type | Description |
|---|---|---|---|
| `Enabled` | `1` | `0` / `1` | Master enable toggle (`Ctrl+Alt+H`) |
| `AutoHideTop` | `1` | `0` / `1` | Auto-hide top bar (address bar + window controls) |
| `AutoHideLeft` | `1` | `0` / `1` | Auto-hide vertical tabs sidebar |
| `HideEdgeBorders` | `1` | `0` / `1` | Push right & bottom bezel borders off-screen |
| `HideRoundedCorners` | `1` | `0` / `1` | Disable DWM rounding & trim viewport corner arcs |
| `HideTopRoundedCorners` | `1` | `0` / `1` | Apply corner trim to the top edge (set `0` for zero top trim) |
| `SmoothAnimation` | `1` | `0` / `1` | Enable smooth slide animation |
| `AutoDetectChromeSize` | `1` | `0` / `1` | Auto-detect Edge bar sizes via UI Automation |
| `AnimationDurationMs` | `140` | `40 – 600` | Slide animation duration in milliseconds |
| `ManualTopOffsetPx` | `0` | `0 – 300` | Manual top chrome height in pixels (`0` = auto) |
| `ManualLeftOffsetPx` | `0` | `0 – 200` | Manual vertical tabs width in pixels (`0` = auto) |
| `RoundedCornerTrimPx` | `0` | `0 – 24` | Manual corner trim override in pixels (`0` = `3.5 DIP` auto) |
| `MinRightBorderBleedPx` | `2` | `0 – 40` | Minimum right-edge border trim in pixels |
| `MinBottomBorderBleedPx` | `2` | `0 – 40` | Minimum bottom-edge border trim in pixels |
| `TaskbarHoverApproachPx` | `8` | `2 – 24` | Bottom-edge distance that retracts Edge for auto-hide Taskbar |
| `HoverTriggerPx` | `3` | `1 – 24` | Top/left screen-edge trigger sensitivity in pixels |
| `HideDelayMs` | `350` | `50 – 3000` | Delay before hiding after cursor leaves chrome |
| `TopKeepOpenExtraPx` | `28` | `0 – 150` | Extra vertical buffer below top bar while open |
| `LeftExpandedKeepOpenPx` | `280` | `120 – 600` | Horizontal keep-open zone for hover-expanded vertical tabs |
| `BottomTaskbarMarginPx` | `2` | `0 – 24` | Bottom margin retracted when approaching auto-hide Taskbar |
| `TargetProcesses` | `msedge` | Comma-separated | Target browser process names (e.g. `msedge, chrome, brave`) |

---

## How It Works

1. **Borderless Repositioning (`SWP_NOSENDCHANGING`):** When a target browser window is maximized (or covers $\ge 85\%$ of the work area), `AutoHideBrowser` restores it out of OS-enforced maximize clamping and uses `SetWindowPos` with `SWP_NOSENDCHANGING` (plus DWM extended frame compensation) so the window can extend past `SM_CYMAXTRACK` and slide chrome cleanly off-screen without shrinking the viewport.
2. **Geometry-Pruned UIA Detection:** Rather than scanning the entire web DOM, `UiaHelper` performs a geometry-pruned DFS over container elements (`Window`, `Pane`, `Group`, `Custom`) up to depth `24` (max `300` nodes, typically `~22` visited), stopping immediately at `UIA_DocumentControlTypeId` to measure exact top, left, right, and bottom chrome offsets.
3. **Symmetric Corner Geometry:** Edge's internal rounded viewport has radius $R \approx 8\text{ DIP}$. Because a rounded corner protrudes diagonally by $R(1 - \frac{\sqrt{2}}{2}) \approx 2.34\text{ DIP}$, a symmetric `3.5 DIP` trim on all four edges pushes the curved corner pixels completely off-screen while keeping headers uncropped and scrollbars reachable.

---

## Building from Source

### Prerequisites
- [MSYS2](https://www.msys2.org/) with `mingw-w64-x86_64-gcc` (`C:\msys64\mingw64\bin\g++.exe`)

### Build Command
```cmd
src\native\build.bat
```
This outputs a standalone stripped binary at `app\AutoHideBrowser.exe` compiled with `-std=c++17 -Os -s -Wall -Wextra -fno-exceptions -fno-rtti` and linked only against Windows system libraries.

---

## Troubleshooting & FAQ

- **Vertical tabs didn't hide right after enabling them:** Right-click the tray icon → **Re-detect Bar Sizes**, then move your cursor onto the webpage area (`X > 280px`).
- **A webpage's sticky top bar is still slightly trimmed:** Right-click the tray icon and uncheck **Trim Top Rounded Corners**, or reduce `RoundedCornerTrimPx` in **Settings...**.
- **Edge didn't attach automatically:** Ensure the Edge window is **Maximized** (or $\ge 85\%$ of the screen) and not already in `F11` fullscreen mode.
- **I manually dragged/resized Edge and auto-hide paused:** That is intentional so AutoHideBrowser never fights manual window placement. Maximize Edge again or click **Restore Browser Windows** in the tray menu to re-attach.

---

## Contributing

Contributions, bug reports, and feature ideas are welcome! Please check [`CONTRIBUTING.md`](CONTRIBUTING.md) before opening a pull request.

## License

Released under the [MIT License](LICENSE).
