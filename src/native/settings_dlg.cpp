#include "settings_dlg.h"
#include <math.h>
#include <wchar.h>

enum {
    IDC_CHK_ENABLED = 1001,
    IDC_CHK_TOP,
    IDC_CHK_LEFT,
    IDC_CHK_BORDERS,
    IDC_CHK_CORNERS,
    IDC_CHK_TOP_CORNERS,
    IDC_CHK_SMOOTH,
    IDC_CHK_AUTODETECT,
    IDC_EDIT_ANIM_MS,
    IDC_EDIT_TRIGGER_PX,
    IDC_EDIT_HIDE_DELAY_MS,
    IDC_EDIT_TOP_EXTRA_PX,
    IDC_EDIT_LEFT_KEEP_PX,
    IDC_EDIT_CORNER_TRIM_PX,
    IDC_EDIT_MIN_RIGHT_PX,
    IDC_EDIT_MIN_BOTTOM_PX,
    IDC_EDIT_TASKBAR_APPROACH_PX,
    IDC_EDIT_BOTTOM_MARGIN_PX,
    IDC_EDIT_MANUAL_TOP_PX,
    IDC_EDIT_MANUAL_LEFT_PX,
    IDC_EDIT_PROCESSES
};

struct SettingsDlgState {
    HWND ownerHwnd;
    AppSettings* targetSettings;
    HFONT font;
    HFONT boldFont;
    bool registered;
};

static SettingsDlgState g_dlg = {};
static HWND g_settingsHwnd = nullptr;

typedef UINT(WINAPI* PFN_GetDpiForSystem)();

static int ScaleDpi(int logicalPx, UINT dpi) {
    return (int)lround((double)logicalPx * dpi / 96.0);
}

static UINT GetSystemDpiSafe() {
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32) {
        auto pfn = reinterpret_cast<PFN_GetDpiForSystem>(
            reinterpret_cast<void*>(GetProcAddress(u32, "GetDpiForSystem")));
        if (pfn) {
            UINT d = pfn();
            if (d != 0) return d;
        }
    }
    return 96;
}

static void SetControlFont(HWND hwnd, HFONT font) {
    SendMessageW(hwnd, WM_SETFONT, (WPARAM)font, TRUE);
}

static void SetEditInt(HWND dlg, int id, int val) {
    wchar_t buf[32];
    _snwprintf(buf, 31, L"%d", val);
    buf[31] = L'\0';
    SetDlgItemTextW(dlg, id, buf);
}

static int GetEditInt(HWND dlg, int id, int fallback) {
    wchar_t buf[32] = {};
    if (GetDlgItemTextW(dlg, id, buf, 32) == 0) {
        return fallback;
    }
    return _wtoi(buf);
}

static void AddCheck(HWND parent, HINSTANCE hInst, HFONT font, int id, const wchar_t* text, bool checked, int x, int y, int w, int h) {
    HWND ctrl = CreateWindowExW(
        0, L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
        x, y, w, h,
        parent, (HMENU)(INT_PTR)id, hInst, nullptr);
    SetControlFont(ctrl, font);
    SendMessageW(ctrl, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
}

static void AddNumericRow(
    HWND parent,
    HINSTANCE hInst,
    HFONT font,
    int id,
    const wchar_t* label,
    int value,
    int x,
    int y,
    int labelW,
    int editW,
    int rowH) {
    HWND lbl = CreateWindowExW(
        0, L"STATIC", label,
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
        x, y, labelW, rowH,
        parent, nullptr, hInst, nullptr);
    SetControlFont(lbl, font);

    HWND edit = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER | ES_RIGHT,
        x + labelW + 8, y, editW, rowH,
        parent, (HMENU)(INT_PTR)id, hInst, nullptr);
    SetControlFont(edit, font);
    SetEditInt(parent, id, value);
}

static LRESULT CALLBACK SettingsWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            if (id == IDOK) {
                AppSettings updated = *g_dlg.targetSettings;
                updated.enabled = IsDlgButtonChecked(hwnd, IDC_CHK_ENABLED) == BST_CHECKED;
                updated.autoHideTop = IsDlgButtonChecked(hwnd, IDC_CHK_TOP) == BST_CHECKED;
                updated.autoHideLeft = IsDlgButtonChecked(hwnd, IDC_CHK_LEFT) == BST_CHECKED;
                updated.hideEdgeBorders = IsDlgButtonChecked(hwnd, IDC_CHK_BORDERS) == BST_CHECKED;
                updated.hideRoundedCorners = IsDlgButtonChecked(hwnd, IDC_CHK_CORNERS) == BST_CHECKED;
                updated.hideTopRoundedCorners = IsDlgButtonChecked(hwnd, IDC_CHK_TOP_CORNERS) == BST_CHECKED;
                updated.smoothAnimation = IsDlgButtonChecked(hwnd, IDC_CHK_SMOOTH) == BST_CHECKED;
                updated.autoDetectChromeSize = IsDlgButtonChecked(hwnd, IDC_CHK_AUTODETECT) == BST_CHECKED;

                updated.animationDurationMs = GetEditInt(hwnd, IDC_EDIT_ANIM_MS, updated.animationDurationMs);
                updated.hoverTriggerPx = GetEditInt(hwnd, IDC_EDIT_TRIGGER_PX, updated.hoverTriggerPx);
                updated.hideDelayMs = GetEditInt(hwnd, IDC_EDIT_HIDE_DELAY_MS, updated.hideDelayMs);
                updated.topKeepOpenExtraPx = GetEditInt(hwnd, IDC_EDIT_TOP_EXTRA_PX, updated.topKeepOpenExtraPx);
                updated.leftExpandedKeepOpenPx = GetEditInt(hwnd, IDC_EDIT_LEFT_KEEP_PX, updated.leftExpandedKeepOpenPx);
                updated.roundedCornerTrimPx = GetEditInt(hwnd, IDC_EDIT_CORNER_TRIM_PX, updated.roundedCornerTrimPx);
                updated.minRightBorderBleedPx = GetEditInt(hwnd, IDC_EDIT_MIN_RIGHT_PX, updated.minRightBorderBleedPx);
                updated.minBottomBorderBleedPx = GetEditInt(hwnd, IDC_EDIT_MIN_BOTTOM_PX, updated.minBottomBorderBleedPx);
                updated.taskbarHoverApproachPx = GetEditInt(hwnd, IDC_EDIT_TASKBAR_APPROACH_PX, updated.taskbarHoverApproachPx);
                updated.bottomTaskbarMarginPx = GetEditInt(hwnd, IDC_EDIT_BOTTOM_MARGIN_PX, updated.bottomTaskbarMarginPx);
                updated.manualTopOffsetPx = GetEditInt(hwnd, IDC_EDIT_MANUAL_TOP_PX, updated.manualTopOffsetPx);
                updated.manualLeftOffsetPx = GetEditInt(hwnd, IDC_EDIT_MANUAL_LEFT_PX, updated.manualLeftOffsetPx);

                GetDlgItemTextW(hwnd, IDC_EDIT_PROCESSES, updated.targetProcesses, 256);
                NormalizeSettings(&updated);
                *g_dlg.targetSettings = updated;
                SaveSettings(g_dlg.targetSettings);

                if (g_dlg.ownerHwnd) {
                    PostMessageW(g_dlg.ownerHwnd, WM_APP_SETTINGS_SAVED, 0, 0);
                }
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == IDCANCEL) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            if (g_dlg.font) {
                DeleteObject(g_dlg.font);
                g_dlg.font = nullptr;
            }
            if (g_dlg.boldFont) {
                DeleteObject(g_dlg.boldFont);
                g_dlg.boldFont = nullptr;
            }
            g_settingsHwnd = nullptr;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

HWND GetOpenSettingsWindow() {
    return g_settingsHwnd;
}

void ShowSettingsDialog(
    HINSTANCE hInst,
    HWND ownerHwnd,
    AppSettings* settings,
    bool hasTop, int liveTop,
    bool hasLeft, int liveLeft,
    bool hasRight, int liveRight,
    bool hasBottom, int liveBottom) {
    if (g_settingsHwnd && IsWindow(g_settingsHwnd)) {
        SetForegroundWindow(g_settingsHwnd);
        return;
    }

    const wchar_t* clsName = L"AutoHideBrowserSettingsClass";
    if (!g_dlg.registered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = SettingsWndProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = clsName;
        RegisterClassExW(&wc);
        g_dlg.registered = true;
    }

    g_dlg.ownerHwnd = ownerHwnd;
    g_dlg.targetSettings = settings;

    UINT dpi = GetSystemDpiSafe();
    int clientW = ScaleDpi(470, dpi);
    int clientH = ScaleDpi(664, dpi);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    RECT winRect = {0, 0, clientW, clientH};
    AdjustWindowRectEx(&winRect, style, FALSE, 0);
    int winW = winRect.right - winRect.left;
    int winH = winRect.bottom - winRect.top;

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int posX = (screenW - winW) / 2;
    int posY = (screenH - winH) / 2;

    g_settingsHwnd = CreateWindowExW(
        0, clsName, L"AutoHideBrowser Settings",
        style, posX, posY, winW, winH,
        nullptr, nullptr, hInst, nullptr);

    if (!g_settingsHwnd) return;

    int fontH = -MulDiv(9, (int)dpi, 72);
    g_dlg.font = CreateFontW(fontH, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    g_dlg.boldFont = CreateFontW(fontH, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    int pad = ScaleDpi(14, dpi);
    int fullW = clientW - pad * 2;
    int y = pad;

    wchar_t tStr[24], lStr[24], rStr[24], bStr[24];
    if (hasTop) _snwprintf(tStr, 23, L"%d px", liveTop); else wcscpy_s(tStr, 24, L"N/A");
    if (hasLeft) _snwprintf(lStr, 23, L"%d px", liveLeft); else wcscpy_s(lStr, 24, L"N/A");
    if (hasRight) _snwprintf(rStr, 23, L"%d px", liveRight); else wcscpy_s(rStr, 24, L"N/A");
    if (hasBottom) _snwprintf(bStr, 23, L"%d px", liveBottom); else wcscpy_s(bStr, 24, L"N/A");

    wchar_t liveText[200];
    _snwprintf(liveText, 199, L"Live chrome — Top: %s | Left: %s | Right: %s | Bottom: %s",
               tStr, lStr, rStr, bStr);
    liveText[199] = L'\0';

    int liveH = ScaleDpi(20, dpi);
    HWND lblLive = CreateWindowExW(
        0, L"STATIC", liveText,
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        pad, y, fullW, liveH,
        g_settingsHwnd, nullptr, hInst, nullptr);
    SetControlFont(lblLive, g_dlg.boldFont);
    y += liveH + ScaleDpi(8, dpi);

    int chkH = ScaleDpi(21, dpi);
    int chkStep = ScaleDpi(23, dpi);
    AddCheck(g_settingsHwnd, hInst, g_dlg.font, IDC_CHK_ENABLED, L"Enable AutoHideBrowser (Ctrl+Alt+H)", settings->enabled, pad, y, fullW, chkH); y += chkStep;
    AddCheck(g_settingsHwnd, hInst, g_dlg.font, IDC_CHK_TOP, L"Auto-Hide Top Bar (Address Bar + Min/Max/Close)", settings->autoHideTop, pad, y, fullW, chkH); y += chkStep;
    AddCheck(g_settingsHwnd, hInst, g_dlg.font, IDC_CHK_LEFT, L"Auto-Hide Left Bar (Vertical Tabs)", settings->autoHideLeft, pad, y, fullW, chkH); y += chkStep;
    AddCheck(g_settingsHwnd, hInst, g_dlg.font, IDC_CHK_BORDERS, L"Hide Right && Bottom Edge Borders", settings->hideEdgeBorders, pad, y, fullW, chkH); y += chkStep;
    AddCheck(g_settingsHwnd, hInst, g_dlg.font, IDC_CHK_CORNERS, L"Hide Rounded Corners (Edge Viewport && DWM)", settings->hideRoundedCorners, pad, y, fullW, chkH); y += chkStep;
    AddCheck(g_settingsHwnd, hInst, g_dlg.font, IDC_CHK_TOP_CORNERS, L"Trim Top Rounded Corners (uncheck for 0px top crop)", settings->hideTopRoundedCorners, pad, y, fullW, chkH); y += chkStep;
    AddCheck(g_settingsHwnd, hInst, g_dlg.font, IDC_CHK_SMOOTH, L"Smooth Slide Animation", settings->smoothAnimation, pad, y, fullW, chkH); y += chkStep;
    AddCheck(g_settingsHwnd, hInst, g_dlg.font, IDC_CHK_AUTODETECT, L"Auto-Detect Bar Size via UI Automation", settings->autoDetectChromeSize, pad, y, fullW, chkH); y += chkStep + ScaleDpi(6, dpi);

    int labelW = ScaleDpi(290, dpi);
    int editW = fullW - labelW - 8;
    int rowH = ScaleDpi(23, dpi);
    int rowStep = ScaleDpi(28, dpi);

    AddNumericRow(g_settingsHwnd, hInst, g_dlg.font, IDC_EDIT_ANIM_MS, L"Animation Duration (ms):", settings->animationDurationMs, pad, y, labelW, editW, rowH); y += rowStep;
    AddNumericRow(g_settingsHwnd, hInst, g_dlg.font, IDC_EDIT_TRIGGER_PX, L"Hover Edge Sensitivity (px):", settings->hoverTriggerPx, pad, y, labelW, editW, rowH); y += rowStep;
    AddNumericRow(g_settingsHwnd, hInst, g_dlg.font, IDC_EDIT_HIDE_DELAY_MS, L"Auto-Hide Delay (ms):", settings->hideDelayMs, pad, y, labelW, editW, rowH); y += rowStep;
    AddNumericRow(g_settingsHwnd, hInst, g_dlg.font, IDC_EDIT_TOP_EXTRA_PX, L"Top Bar Keep-Open Margin (px):", settings->topKeepOpenExtraPx, pad, y, labelW, editW, rowH); y += rowStep;
    AddNumericRow(g_settingsHwnd, hInst, g_dlg.font, IDC_EDIT_LEFT_KEEP_PX, L"Vertical Tabs Expanded Zone (px):", settings->leftExpandedKeepOpenPx, pad, y, labelW, editW, rowH); y += rowStep;
    AddNumericRow(g_settingsHwnd, hInst, g_dlg.font, IDC_EDIT_CORNER_TRIM_PX, L"Rounded Corner Trim (px, 0=Auto):", settings->roundedCornerTrimPx, pad, y, labelW, editW, rowH); y += rowStep;
    AddNumericRow(g_settingsHwnd, hInst, g_dlg.font, IDC_EDIT_MIN_RIGHT_PX, L"Min Right Border Trim (px):", settings->minRightBorderBleedPx, pad, y, labelW, editW, rowH); y += rowStep;
    AddNumericRow(g_settingsHwnd, hInst, g_dlg.font, IDC_EDIT_MIN_BOTTOM_PX, L"Min Bottom Border Trim (px):", settings->minBottomBorderBleedPx, pad, y, labelW, editW, rowH); y += rowStep;
    AddNumericRow(g_settingsHwnd, hInst, g_dlg.font, IDC_EDIT_TASKBAR_APPROACH_PX, L"Taskbar Hover Approach (px):", settings->taskbarHoverApproachPx, pad, y, labelW, editW, rowH); y += rowStep;
    AddNumericRow(g_settingsHwnd, hInst, g_dlg.font, IDC_EDIT_BOTTOM_MARGIN_PX, L"Bottom Taskbar Margin (px):", settings->bottomTaskbarMarginPx, pad, y, labelW, editW, rowH); y += rowStep;
    AddNumericRow(g_settingsHwnd, hInst, g_dlg.font, IDC_EDIT_MANUAL_TOP_PX, L"Manual Top Offset (px, 0=Auto):", settings->manualTopOffsetPx, pad, y, labelW, editW, rowH); y += rowStep;
    AddNumericRow(g_settingsHwnd, hInst, g_dlg.font, IDC_EDIT_MANUAL_LEFT_PX, L"Manual Left Offset (px, 0=Auto):", settings->manualLeftOffsetPx, pad, y, labelW, editW, rowH); y += rowStep;

    HWND lblProc = CreateWindowExW(
        0, L"STATIC", L"Target Processes (comma-separated):",
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
        pad, y, labelW, rowH,
        g_settingsHwnd, nullptr, hInst, nullptr);
    SetControlFont(lblProc, g_dlg.font);

    HWND editProc = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", settings->targetProcesses,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
        pad + labelW + 8, y, editW, rowH,
        g_settingsHwnd, (HMENU)(INT_PTR)IDC_EDIT_PROCESSES, hInst, nullptr);
    SetControlFont(editProc, g_dlg.font);

    int btnW = ScaleDpi(88, dpi);
    int btnH = ScaleDpi(28, dpi);
    int btnY = clientH - pad - btnH;

    HWND btnSave = CreateWindowExW(
        0, L"BUTTON", L"Save",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
        clientW - pad - btnW * 2 - ScaleDpi(8, dpi), btnY, btnW, btnH,
        g_settingsHwnd, (HMENU)(INT_PTR)IDOK, hInst, nullptr);
    SetControlFont(btnSave, g_dlg.font);

    HWND btnCancel = CreateWindowExW(
        0, L"BUTTON", L"Cancel",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
        clientW - pad - btnW, btnY, btnW, btnH,
        g_settingsHwnd, (HMENU)(INT_PTR)IDCANCEL, hInst, nullptr);
    SetControlFont(btnCancel, g_dlg.font);

    ShowWindow(g_settingsHwnd, SW_SHOW);
    UpdateWindow(g_settingsHwnd);
}
