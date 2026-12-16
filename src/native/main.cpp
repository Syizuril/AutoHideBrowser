#include "controller.h"
#include "settings.h"
#include "settings_dlg.h"
#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>
#include <windows.h>
#include <wchar.h>

#define HOTKEY_TOGGLE_ID 0x4148
#define TIMER_TICK_ID 1
#define TIMER_FOCUS_DEBOUNCE_ID 2

#define WM_APP_TRAY (WM_APP + 1)
#define WM_APP_WAKE_TICK (WM_APP + 2)
#define WM_APP_ARM_FOCUS (WM_APP + 3)

enum {
    IDM_ACTIVE = 2001,
    IDM_TOP,
    IDM_LEFT,
    IDM_BORDERS,
    IDM_CORNERS,
    IDM_TOP_CORNERS,
    IDM_SMOOTH,
    IDM_REDETECT,
    IDM_SETTINGS,
    IDM_RESTORE,
    IDM_SCROLLBAR,
    IDM_STARTUP,
    IDM_EXIT
};

static const wchar_t* RUN_REG_PATH = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* RUN_VAL_NAME = L"AutoHideBrowser";

static HINSTANCE g_hInst = nullptr;
static HWND g_mainHwnd = nullptr;
static UINT g_taskbarCreatedMsg = 0;
static AppSettings g_settings = {};
static AutoHideController* g_controller = nullptr;
static HICON g_activeIcon = nullptr;
static HICON g_pausedIcon = nullptr;
static UINT g_currentTickIntervalMs = 0;

static void SetProcessDpiAwareV2() {
    typedef BOOL(WINAPI* PFN_SetProcessDpiAwarenessContext)(HANDLE);
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32) {
        auto pfn = reinterpret_cast<PFN_SetProcessDpiAwarenessContext>(
            reinterpret_cast<void*>(GetProcAddress(u32, "SetProcessDpiAwarenessContext")));
        if (pfn) {
            pfn(reinterpret_cast<HANDLE>((INT_PTR)-4));
            return;
        }
    }
    SetProcessDPIAware();
}

static void FillRoundedRectPixels(
    DWORD* pixels,
    int size,
    int x0, int y0, int w, int h,
    int radius,
    DWORD argb) {
    int x1 = x0 + w - 1;
    int y1 = y0 + h - 1;
    for (int y = y0; y <= y1; ++y) {
        if (y < 0 || y >= size) continue;
        for (int x = x0; x <= x1; ++x) {
            if (x < 0 || x >= size) continue;
            int dx = 0;
            int dy = 0;
            if (x < x0 + radius && y < y0 + radius) {
                dx = (x0 + radius) - x;
                dy = (y0 + radius) - y;
            } else if (x > x1 - radius && y < y0 + radius) {
                dx = x - (x1 - radius);
                dy = (y0 + radius) - y;
            } else if (x < x0 + radius && y > y1 - radius) {
                dx = (x0 + radius) - x;
                dy = y - (y1 - radius);
            } else if (x > x1 - radius && y > y1 - radius) {
                dx = x - (x1 - radius);
                dy = y - (y1 - radius);
            }
            if (dx * dx + dy * dy <= radius * radius) {
                pixels[y * size + x] = argb;
            }
        }
    }
}

static void FillRectPixels(DWORD* pixels, int size, int x0, int y0, int w, int h, DWORD argb) {
    for (int y = y0; y < y0 + h; ++y) {
        if (y < 0 || y >= size) continue;
        for (int x = x0; x < x0 + w; ++x) {
            if (x < 0 || x >= size) continue;
            pixels[y * size + x] = argb;
        }
    }
}

static HICON CreateTrayMonitorIcon(bool active) {
    const int size = 32;
    BITMAPV5HEADER bi = {};
    bi.bV5Size = sizeof(BITMAPV5HEADER);
    bi.bV5Width = size;
    bi.bV5Height = -size; // top-down DIB
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask = 0x00FF0000;
    bi.bV5GreenMask = 0x0000FF00;
    bi.bV5BlueMask = 0x000000FF;
    bi.bV5AlphaMask = 0xFF000000;

    void* bits = nullptr;
    HDC hdc = GetDC(nullptr);
    HBITMAP hColor = CreateDIBSection(hdc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, hdc);
    if (!hColor || !bits) {
        if (hColor) DeleteObject(hColor);
        return LoadIconW(nullptr, IDI_APPLICATION);
    }

    DWORD* px = static_cast<DWORD*>(bits);
    ZeroMemory(px, size * size * sizeof(DWORD));

    DWORD accent = active ? 0xFF0078D4u : 0xFF737373u;
    DWORD inner = active ? 0xFFE1F2FFu : 0xFFDCDCDCu;
    DWORD bar = active ? 0xFF005A9Eu : 0xFF5A5A5Au;

    FillRoundedRectPixels(px, size, 2, 4, 28, 22, 4, accent);
    FillRoundedRectPixels(px, size, 5, 8, 22, 15, 2, inner);
    FillRectPixels(px, size, 5, 7, 22, 3, bar);
    FillRectPixels(px, size, 5, 10, 4, 13, bar);
    FillRectPixels(px, size, 12, 26, 8, 3, accent);
    FillRectPixels(px, size, 9, 28, 14, 2, accent);

    HBITMAP hMask = CreateBitmap(size, size, 1, 1, nullptr);
    ICONINFO ii = {};
    ii.fIcon = TRUE;
    ii.hbmMask = hMask;
    ii.hbmColor = hColor;
    HICON hIcon = CreateIconIndirect(&ii);

    DeleteObject(hMask);
    DeleteObject(hColor);
    return hIcon ? hIcon : LoadIconW(nullptr, IDI_APPLICATION);
}

static void RegisterOrUpdateTrayIcon(DWORD msg) {
    if (!g_mainHwnd) return;
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_mainHwnd;
    nid.uID = 1;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = WM_APP_TRAY;
    nid.hIcon = g_settings.enabled ? g_activeIcon : g_pausedIcon;
    wcscpy_s(
        nid.szTip,
        128,
        g_settings.enabled
            ? L"AutoHideBrowser: Active (Ctrl+Alt+H)"
            : L"AutoHideBrowser: Paused (Ctrl+Alt+H)");
    Shell_NotifyIconW(msg, &nid);
}

static void RemoveTrayIcon() {
    if (!g_mainHwnd) return;
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_mainHwnd;
    nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
}

static void UpdateTickTimer() {
    if (!g_mainHwnd || !g_controller) return;

    UINT desiredMs = 0;
    if (g_settings.enabled) {
        if (g_controller->NeedsFastTimer()) {
            desiredMs = 16;
        } else if (g_controller->IsTargetActive()) {
            desiredMs = 33;
        } else if (g_controller->IsInFullscreenWatch()) {
            desiredMs = 200;
        }
    }

    if (desiredMs != g_currentTickIntervalMs) {
        if (desiredMs == 0) {
            KillTimer(g_mainHwnd, TIMER_TICK_ID);
        } else {
            SetTimer(g_mainHwnd, TIMER_TICK_ID, desiredMs, nullptr);
        }
        g_currentTickIntervalMs = desiredMs;
    }
}

static void RunTickAndSyncTimer() {
    if (!g_controller) return;
    g_controller->Tick();
    UpdateTickTimer();
}

static bool IsStartupEnabled() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_REG_PATH, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return false;
    }
    DWORD type = 0;
    DWORD size = 0;
    LONG res = RegQueryValueExW(key, RUN_VAL_NAME, nullptr, &type, nullptr, &size);
    RegCloseKey(key);
    return res == ERROR_SUCCESS;
}

static void ToggleStartup() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_REG_PATH, 0, KEY_READ | KEY_WRITE, &key) != ERROR_SUCCESS) {
        return;
    }

    if (IsStartupEnabled()) {
        RegDeleteValueW(key, RUN_VAL_NAME);
    } else {
        wchar_t exePath[MAX_PATH] = {};
        DWORD len = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        if (len > 0 && len < MAX_PATH - 4) {
            wchar_t quoted[MAX_PATH + 4] = {};
            _snwprintf(quoted, MAX_PATH + 3, L"\"%s\"", exePath);
            DWORD bytes = (DWORD)((wcslen(quoted) + 1) * sizeof(wchar_t));
            RegSetValueExW(key, RUN_VAL_NAME, 0, REG_SZ, reinterpret_cast<const BYTE*>(quoted), bytes);
        }
    }
    RegCloseKey(key);
}

static void ToggleEnabled() {
    g_settings.enabled = !g_settings.enabled;
    SaveSettings(&g_settings);
    if (g_controller) {
        g_controller->OnSettingsChanged();
    }
    RegisterOrUpdateTrayIcon(NIM_MODIFY);
    RunTickAndSyncTimer();
}

static void ShowTrayMenu(HWND hwnd) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    auto addToggle = [menu](UINT id, const wchar_t* text, bool checked) {
        AppendMenuW(menu, MF_STRING | (checked ? MF_CHECKED : MF_UNCHECKED), id, text);
    };

    addToggle(IDM_ACTIVE, L"Active (Ctrl+Alt+H)", g_settings.enabled);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    addToggle(IDM_TOP, L"Auto-Hide Top Bar (Address + Min/Max/Close)", g_settings.autoHideTop);
    addToggle(IDM_LEFT, L"Auto-Hide Left Bar (Vertical Tabs)", g_settings.autoHideLeft);
    addToggle(IDM_BORDERS, L"Hide Right && Bottom Edge Borders", g_settings.hideEdgeBorders);
    addToggle(IDM_CORNERS, L"Hide Rounded Corners", g_settings.hideRoundedCorners);
    addToggle(IDM_TOP_CORNERS, L"Trim Top Rounded Corners", g_settings.hideTopRoundedCorners);
    addToggle(IDM_SMOOTH, L"Smooth Slide Animation", g_settings.smoothAnimation);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_REDETECT, L"Re-detect Bar Sizes");
    AppendMenuW(menu, MF_STRING, IDM_SETTINGS, L"Settings...");
    AppendMenuW(menu, MF_STRING, IDM_RESTORE, L"Restore Browser Windows");
    AppendMenuW(menu, MF_STRING, IDM_SCROLLBAR, L"Open Windows Scrollbar Settings");
    addToggle(IDM_STARTUP, L"Start with Windows", IsStartupEnabled());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_EXIT, L"Exit");

    POINT pt = {};
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

static void CALLBACK WinEventProc(
    HWINEVENTHOOK,
    DWORD event,
    HWND,
    LONG,
    LONG,
    DWORD,
    DWORD) {
    if (!g_mainHwnd) return;
    if (event == EVENT_SYSTEM_FOREGROUND) {
        PostMessageW(g_mainHwnd, WM_APP_WAKE_TICK, 0, 0);
    } else if (event == EVENT_OBJECT_FOCUS) {
        PostMessageW(g_mainHwnd, WM_APP_ARM_FOCUS, 0, 0);
    }
}

static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g_taskbarCreatedMsg != 0 && msg == g_taskbarCreatedMsg) {
        RegisterOrUpdateTrayIcon(NIM_ADD);
        return 0;
    }

    switch (msg) {
        case WM_HOTKEY:
            if (wParam == HOTKEY_TOGGLE_ID) {
                ToggleEnabled();
                return 0;
            }
            break;

        case WM_TIMER:
            if (wParam == TIMER_TICK_ID) {
                RunTickAndSyncTimer();
                return 0;
            }
            if (wParam == TIMER_FOCUS_DEBOUNCE_ID) {
                KillTimer(hwnd, TIMER_FOCUS_DEBOUNCE_ID);
                if (g_controller) {
                    g_controller->OnFocusChanged();
                    RunTickAndSyncTimer();
                }
                return 0;
            }
            break;

        case WM_APP_WAKE_TICK:
            RunTickAndSyncTimer();
            return 0;

        case WM_APP_ARM_FOCUS:
            if (g_settings.enabled) {
                SetTimer(hwnd, TIMER_FOCUS_DEBOUNCE_ID, 40, nullptr);
            }
            return 0;

        case WM_APP_SETTINGS_SAVED:
            if (g_controller) {
                g_controller->OnSettingsChanged();
            }
            RegisterOrUpdateTrayIcon(NIM_MODIFY);
            RunTickAndSyncTimer();
            return 0;

        case WM_APP_TRAY:
            if (LOWORD(lParam) == WM_RBUTTONUP || LOWORD(lParam) == WM_CONTEXTMENU) {
                ShowTrayMenu(hwnd);
                return 0;
            }
            if (LOWORD(lParam) == WM_LBUTTONDBLCLK) {
                ToggleEnabled();
                return 0;
            }
            break;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDM_ACTIVE:
                    ToggleEnabled();
                    return 0;
                case IDM_TOP:
                    g_settings.autoHideTop = !g_settings.autoHideTop;
                    SaveSettings(&g_settings);
                    if (g_controller) g_controller->OnSettingsChanged();
                    RunTickAndSyncTimer();
                    return 0;
                case IDM_LEFT:
                    g_settings.autoHideLeft = !g_settings.autoHideLeft;
                    SaveSettings(&g_settings);
                    if (g_controller) g_controller->OnSettingsChanged();
                    RunTickAndSyncTimer();
                    return 0;
                case IDM_BORDERS:
                    g_settings.hideEdgeBorders = !g_settings.hideEdgeBorders;
                    SaveSettings(&g_settings);
                    if (g_controller) g_controller->OnSettingsChanged();
                    RunTickAndSyncTimer();
                    return 0;
                case IDM_CORNERS:
                    g_settings.hideRoundedCorners = !g_settings.hideRoundedCorners;
                    SaveSettings(&g_settings);
                    if (g_controller) g_controller->OnSettingsChanged();
                    RunTickAndSyncTimer();
                    return 0;
                case IDM_TOP_CORNERS:
                    g_settings.hideTopRoundedCorners = !g_settings.hideTopRoundedCorners;
                    SaveSettings(&g_settings);
                    if (g_controller) g_controller->OnSettingsChanged();
                    RunTickAndSyncTimer();
                    return 0;
                case IDM_SMOOTH:
                    g_settings.smoothAnimation = !g_settings.smoothAnimation;
                    SaveSettings(&g_settings);
                    if (g_controller) g_controller->OnSettingsChanged();
                    RunTickAndSyncTimer();
                    return 0;
                case IDM_REDETECT:
                    if (g_controller) {
                        g_controller->ForceRedetect();
                        RunTickAndSyncTimer();
                    }
                    return 0;
                case IDM_SETTINGS: {
                    int t = 0, l = 0, r = 0, b = 0;
                    bool ht = g_controller && g_controller->GetLiveDetectedTop(&t);
                    bool hl = g_controller && g_controller->GetLiveDetectedLeft(&l);
                    bool hr = g_controller && g_controller->GetLiveDetectedRight(&r);
                    bool hb = g_controller && g_controller->GetLiveDetectedBottom(&b);
                    ShowSettingsDialog(g_hInst, hwnd, &g_settings, ht, t, hl, l, hr, r, hb, b);
                    return 0;
                }
                case IDM_RESTORE:
                    if (g_controller) {
                        g_controller->RestoreAllWindows();
                        g_controller->ReattachAll();
                        UpdateTickTimer();
                    }
                    return 0;
                case IDM_SCROLLBAR:
                    ShellExecuteW(nullptr, L"open", L"ms-settings:easeofaccess-visualeffects", nullptr, nullptr, SW_SHOWNORMAL);
                    return 0;
                case IDM_STARTUP:
                    ToggleStartup();
                    return 0;
                case IDM_EXIT:
                    DestroyWindow(hwnd);
                    return 0;
            }
            break;

        case WM_QUERYENDSESSION:
            if (g_controller) {
                g_controller->RestoreAllWindows();
            }
            return TRUE;

        case WM_ENDSESSION:
            if (wParam && g_controller) {
                g_controller->RestoreAllWindows();
            }
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, TIMER_TICK_ID);
            KillTimer(hwnd, TIMER_FOCUS_DEBOUNCE_ID);
            UnregisterHotKey(hwnd, HOTKEY_TOGGLE_ID);
            RemoveTrayIcon();
            if (g_controller) {
                g_controller->RestoreAllWindows();
            }
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"AutoHideBrowser_SingleInstance_Mutex");
    if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(hMutex);
        return 0;
    }

    SetProcessDpiAwareV2();

    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g_hInst = hInstance;

    LoadSettings(&g_settings);

    const wchar_t* clsName = L"AutoHideBrowserTrayWindow";
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = clsName;
    if (!RegisterClassExW(&wc)) {
        if (SUCCEEDED(coHr)) CoUninitialize();
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    g_taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");
    g_mainHwnd = CreateWindowExW(
        0, clsName, L"AutoHideBrowser",
        0, 0, 0, 0, 0,
        nullptr, nullptr, hInstance, nullptr);

    if (!g_mainHwnd) {
        if (SUCCEEDED(coHr)) CoUninitialize();
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    g_activeIcon = CreateTrayMonitorIcon(true);
    g_pausedIcon = CreateTrayMonitorIcon(false);
    RegisterOrUpdateTrayIcon(NIM_ADD);

    RegisterHotKey(g_mainHwnd, HOTKEY_TOGGLE_ID, MOD_CONTROL | MOD_ALT, 'H');

    AutoHideController controller(&g_settings);
    g_controller = &controller;

    HWINEVENTHOOK fgHook = SetWinEventHook(
        EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
        nullptr, WinEventProc, 0, 0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);

    HWINEVENTHOOK focusHook = SetWinEventHook(
        EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS,
        nullptr, WinEventProc, 0, 0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);

    // Run an initial check in case Edge is already foreground at launch.
    RunTickAndSyncTimer();

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        HWND dlg = GetOpenSettingsWindow();
        if (dlg && IsDialogMessageW(dlg, &msg)) {
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (fgHook) UnhookWinEvent(fgHook);
    if (focusHook) UnhookWinEvent(focusHook);

    g_controller->RestoreAllWindows();
    g_controller = nullptr;

    if (g_activeIcon) DestroyIcon(g_activeIcon);
    if (g_pausedIcon) DestroyIcon(g_pausedIcon);

    if (SUCCEEDED(coHr)) CoUninitialize();
    if (hMutex) CloseHandle(hMutex);
    return 0;
}
