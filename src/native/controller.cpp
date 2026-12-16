#include "controller.h"
#include <dwmapi.h>
#include <math.h>
#include <wchar.h>

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif

#ifndef DWMWCP_DEFAULT
#define DWMWCP_DEFAULT 0
#endif

#ifndef DWMWCP_DONOTROUND
#define DWMWCP_DONOTROUND 1
#endif

#ifndef SWP_NOSENDCHANGING
#define SWP_NOSENDCHANGING 0x0400
#endif

typedef UINT(WINAPI* PFN_GetDpiForWindow)(HWND);

static UINT SafeGetDpiForWindow(HWND hwnd) {
    static PFN_GetDpiForWindow pfn = nullptr;
    static bool checked = false;
    if (!checked) {
        checked = true;
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        if (u32) {
            pfn = reinterpret_cast<PFN_GetDpiForWindow>(
                reinterpret_cast<void*>(GetProcAddress(u32, "GetDpiForWindow")));
        }
    }
    if (pfn) {
        UINT dpi = pfn(hwnd);
        if (dpi != 0) return dpi;
    }
    return 96;
}

static void TrySetCornerPreference(HWND hwnd, int pref) {
    int p = pref;
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &p, sizeof(p));
}

static bool RoughlyEquals(const RECT& a, const RECT& b, int tol) {
    return abs(a.left - b.left) <= tol &&
           abs(a.top - b.top) <= tol &&
           abs(a.right - b.right) <= tol &&
           abs(a.bottom - b.bottom) <= tol;
}

static float ClampFloat(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static float MoveToward(float current, float target, float maxDelta) {
    if (fabsf(target - current) <= maxDelta) {
        return target;
    }
    return current < target ? current + maxDelta : current - maxDelta;
}

static float EaseOutCubic(float t) {
    float inv = 1.0f - ClampFloat(t, 0.0f, 1.0f);
    return 1.0f - (inv * inv * inv);
}

static bool IsMouseButtonDown() {
    return (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 ||
           (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
}

static bool TryGetMonitorInfoForWindow(HWND hwnd, MONITORINFO* info) {
    info->cbSize = sizeof(MONITORINFO);
    HMONITOR hMon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    if (!hMon) return false;
    return GetMonitorInfoW(hMon, info) != FALSE;
}

static void ClearRegionIfNeeded(ManagedWindowState* st) {
    if (st->hasRegionApplied && IsWindow(st->hwnd)) {
        SetWindowRgn(st->hwnd, nullptr, TRUE);
        st->hasRegionApplied = false;
    }
}

static void InitializeEstimatedDwmMargins(ManagedWindowState* st, UINT dpi) {
    UINT effectiveDpi = dpi == 0 ? 96 : dpi;
    int estBorder = (int)lround(7.0 * effectiveDpi / 96.0);
    st->frameLeft = estBorder;
    st->frameTop = 0;
    st->frameRight = estBorder;
    st->frameBottom = estBorder;
    st->capturedDpi = effectiveDpi;
}

static void TryCaptureStableDwmMargins(ManagedWindowState* st, UINT dpi) {
    RECT winRect = {};
    RECT extRect = {};
    if (!GetWindowRect(st->hwnd, &winRect) ||
        FAILED(DwmGetWindowAttribute(st->hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &extRect, sizeof(RECT)))) {
        return;
    }

    int fl = extRect.left - winRect.left;
    int ft = extRect.top - winRect.top;
    int fr = winRect.right - extRect.right;
    int fb = winRect.bottom - extRect.bottom;

    if (fl < 0 || fl > 24 || ft < 0 || ft > 24 || fr < 0 || fr > 24 || fb < 0 || fb > 24) {
        return;
    }

    // Restored Windows 11 frames have symmetric left/right resize borders; asymmetry indicates DWM is still mid-transition.
    if (abs(fl - fr) > 2) {
        return;
    }

    if (st->wasMaximized && fl == 0 && fr == 0 && fb == 0 &&
        (GetTickCount64() - st->adoptedMs) < 400ULL) {
        return;
    }

    st->frameLeft = fl;
    st->frameTop = ft;
    st->frameRight = fr;
    st->frameBottom = fb;
    st->dwmMarginsCaptured = true;
    if (dpi != 0) {
        st->capturedDpi = dpi;
    }
}

static bool ShouldAdoptWindow(HWND hwnd) {
    if (IsZoomed(hwnd)) {
        return true;
    }

    MONITORINFO monInfo = {};
    RECT winRect = {};
    if (!TryGetMonitorInfoForWindow(hwnd, &monInfo) || !GetWindowRect(hwnd, &winRect)) {
        return false;
    }

    long long workW = (long long)(monInfo.rcWork.right - monInfo.rcWork.left);
    long long workH = (long long)(monInfo.rcWork.bottom - monInfo.rcWork.top);
    long long workArea = workW * workH;
    if (workArea < 1) workArea = 1;

    long long winW = (long long)(winRect.right - winRect.left);
    long long winH = (long long)(winRect.bottom - winRect.top);
    long long winArea = (winW > 0 && winH > 0) ? (winW * winH) : 0;

    return (double)winArea / (double)workArea >= 0.85;
}

static bool IsEligibleMainBrowserWindow(HWND hwnd, bool* outIsFullscreen) {
    *outIsFullscreen = false;

    if (!IsWindow(hwnd) || !IsWindowVisible(hwnd) || IsIconic(hwnd)) {
        return false;
    }

    wchar_t className[128] = {};
    if (GetClassNameW(hwnd, className, 128) == 0 || wcscmp(className, L"Chrome_WidgetWin_1") != 0) {
        return false;
    }

    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    bool hasChromeStyle = (style & (WS_CAPTION | WS_THICKFRAME)) != 0;

    RECT winRect = {};
    MONITORINFO monInfo = {};
    if (GetWindowRect(hwnd, &winRect) && TryGetMonitorInfoForWindow(hwnd, &monInfo)) {
        bool coversMonitor = RoughlyEquals(winRect, monInfo.rcMonitor, 4);
        if (coversMonitor && (style & WS_CAPTION) == 0) {
            *outIsFullscreen = true;
            return true;
        }
    }

    return hasChromeStyle && (style & WS_POPUP) == 0;
}

AutoHideController::AutoHideController(AppSettings* settings)
    : _settings(settings),
      _pidCacheCount(0),
      _lastPidCacheClearMs(GetTickCount64()),
      _lastManagedHwnd(nullptr),
      _lastManagedPid(0),
      _focusHwnd(nullptr),
      _wasMouseDown(false),
      _needsFastTimer(false),
      _isTargetActive(false),
      _isInFullscreenWatch(false) {
    ZeroMemory(_windows, sizeof(_windows));
    ZeroMemory(_pidCache, sizeof(_pidCache));
    ZeroMemory(&_focusState, sizeof(_focusState));
    _uia.Init();
}

AutoHideController::~AutoHideController() {
    RestoreAllWindows();
    _uia.Shutdown();
}

ManagedWindowState* AutoHideController::FindWindowState(HWND hwnd) {
    for (int i = 0; i < MAX_WINDOWS; ++i) {
        if (_windows[i].inUse && _windows[i].hwnd == hwnd) {
            return &_windows[i];
        }
    }
    return nullptr;
}

const ManagedWindowState* AutoHideController::FindWindowStateConst(HWND hwnd) const {
    for (int i = 0; i < MAX_WINDOWS; ++i) {
        if (_windows[i].inUse && _windows[i].hwnd == hwnd) {
            return &_windows[i];
        }
    }
    return nullptr;
}

bool AutoHideController::GetLiveDetectedTop(int* outVal) const {
    const ManagedWindowState* st = FindWindowStateConst(_lastManagedHwnd);
    if (st && st->lastDetectedTopPx > 0) {
        *outVal = st->lastDetectedTopPx;
        return true;
    }
    return false;
}

bool AutoHideController::GetLiveDetectedLeft(int* outVal) const {
    const ManagedWindowState* st = FindWindowStateConst(_lastManagedHwnd);
    if (st) {
        *outVal = st->lastDetectedLeftPx;
        return true;
    }
    return false;
}

bool AutoHideController::GetLiveDetectedRight(int* outVal) const {
    const ManagedWindowState* st = FindWindowStateConst(_lastManagedHwnd);
    if (st) {
        *outVal = st->lastDetectedRightPx;
        return true;
    }
    return false;
}

bool AutoHideController::GetLiveDetectedBottom(int* outVal) const {
    const ManagedWindowState* st = FindWindowStateConst(_lastManagedHwnd);
    if (st) {
        *outVal = st->lastDetectedBottomPx;
        return true;
    }
    return false;
}

void AutoHideController::OnFocusChanged() {
    if (!_settings->enabled) {
        ZeroMemory(&_focusState, sizeof(_focusState));
        _focusHwnd = nullptr;
        return;
    }

    HWND fg = GetForegroundWindow();
    if (!fg || !_lastManagedHwnd || !IsWindow(_lastManagedHwnd)) {
        ZeroMemory(&_focusState, sizeof(_focusState));
        _focusHwnd = nullptr;
        return;
    }

    DWORD fgPid = 0;
    GetWindowThreadProcessId(fg, &fgPid);
    if (fgPid != _lastManagedPid) {
        ZeroMemory(&_focusState, sizeof(_focusState));
        _focusHwnd = nullptr;
        return;
    }

    _focusState = _uia.CheckChromeFocus(_lastManagedHwnd, _lastManagedPid);
    _focusHwnd = _lastManagedHwnd;
}

void AutoHideController::OnSettingsChanged() {
    if (!_settings->enabled) {
        RestoreAllWindows();
        return;
    }

    for (int i = 0; i < MAX_WINDOWS; ++i) {
        if (_windows[i].inUse) {
            _windows[i].userManuallyResized = false;
            TrySetCornerPreference(
                _windows[i].hwnd,
                _settings->hideRoundedCorners ? DWMWCP_DONOTROUND : DWMWCP_DEFAULT);
        }
    }
}

void AutoHideController::ReattachAll() {
    for (int i = 0; i < MAX_WINDOWS; ++i) {
        if (_windows[i].inUse) {
            _windows[i].userManuallyResized = false;
        }
    }
}

void AutoHideController::ForceRedetect() {
    for (int i = 0; i < MAX_WINDOWS; ++i) {
        if (_windows[i].inUse) {
            _windows[i].chromeDetected = false;
            _windows[i].topDetected = false;
            _windows[i].leftDetected = false;
            _windows[i].detectAttempts = 0;
            _windows[i].lastDetectAttemptMs = 0;
            _windows[i].dwmMarginsCaptured = false;
        }
    }
}

void AutoHideController::RestoreAllWindows() {
    for (int i = 0; i < MAX_WINDOWS; ++i) {
        if (_windows[i].inUse) {
            RestoreWindow(&_windows[i]);
            _windows[i].inUse = false;
        }
    }

    _lastManagedHwnd = nullptr;
    _lastManagedPid = 0;
    _focusHwnd = nullptr;
    ZeroMemory(&_focusState, sizeof(_focusState));
    _needsFastTimer = false;
    _isTargetActive = false;
    _isInFullscreenWatch = false;
}

void AutoHideController::PruneClosedWindows() {
    for (int i = 0; i < MAX_WINDOWS; ++i) {
        if (_windows[i].inUse && !IsWindow(_windows[i].hwnd)) {
            if (_lastManagedHwnd == _windows[i].hwnd) {
                _lastManagedHwnd = nullptr;
                _lastManagedPid = 0;
                _focusHwnd = nullptr;
                ZeroMemory(&_focusState, sizeof(_focusState));
            }
            _windows[i].inUse = false;
        }
    }
}

bool AutoHideController::IsTargetBrowserProcess(DWORD pid) {
    if (pid == 0) return false;

    const wchar_t* cachedName = nullptr;
    for (int i = 0; i < _pidCacheCount; ++i) {
        if (_pidCache[i].pid == pid) {
            cachedName = _pidCache[i].name;
            break;
        }
    }

    wchar_t procName[64] = {};
    if (cachedName) {
        wcsncpy_s(procName, 64, cachedName, _TRUNCATE);
    } else {
        HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (hProc) {
            wchar_t fullPath[MAX_PATH] = {};
            DWORD size = MAX_PATH;
            if (QueryFullProcessImageNameW(hProc, 0, fullPath, &size)) {
                const wchar_t* base = wcsrchr(fullPath, L'\\');
                base = base ? (base + 1) : fullPath;
                wcsncpy_s(procName, 64, base, _TRUNCATE);
            }
            CloseHandle(hProc);
        }

        if (_pidCacheCount < MAX_PID_CACHE) {
            _pidCache[_pidCacheCount].pid = pid;
            wcsncpy_s(_pidCache[_pidCacheCount].name, 64, procName, _TRUNCATE);
            _pidCacheCount++;
        }
    }

    if (procName[0] == L'\0') return false;
    return IsProcessTarget(_settings, procName);
}

ManagedWindowState* AutoHideController::AdoptWindow(HWND hwnd, DWORD pid) {
    int freeIdx = -1;
    for (int i = 0; i < MAX_WINDOWS; ++i) {
        if (!_windows[i].inUse) {
            freeIdx = i;
            break;
        }
    }
    if (freeIdx < 0) {
        // Evict oldest inactive slot if full.
        freeIdx = 0;
    }

    RECT originalRect = {};
    GetWindowRect(hwnd, &originalRect);
    bool wasMaximized = IsZoomed(hwnd) != FALSE;
    if (wasMaximized) {
        ShowWindow(hwnd, SW_RESTORE);
    }

    ULONGLONG nowMs = GetTickCount64();
    UINT dpi = SafeGetDpiForWindow(hwnd);

    ManagedWindowState* st = &_windows[freeIdx];
    ZeroMemory(st, sizeof(ManagedWindowState));
    st->inUse = true;
    st->hwnd = hwnd;
    st->pid = pid;
    st->wasMaximized = wasMaximized;
    st->originalRect = originalRect;
    st->lastTickMs = nowMs;
    st->adoptedMs = nowMs;
    st->lastSetWindowPosMs = nowMs;
    st->dwmMarginsCaptured = false;

    InitializeEstimatedDwmMargins(st, dpi);
    if (!wasMaximized) {
        TryCaptureStableDwmMargins(st, dpi);
    }

    if (_settings->hideRoundedCorners) {
        TrySetCornerPreference(hwnd, DWMWCP_DONOTROUND);
    }

    return st;
}

void AutoHideController::Tick() {
    PruneClosedWindows();
    _isInFullscreenWatch = false;

    if (!_settings->enabled) {
        _needsFastTimer = false;
        _isTargetActive = false;
        return;
    }

    ULONGLONG nowMs = GetTickCount64();
    if (nowMs - _lastPidCacheClearMs > 15000ULL) {
        _pidCacheCount = 0;
        _lastPidCacheClearMs = nowMs;
    }

    if (IsMouseButtonDown()) {
        _wasMouseDown = true;
        return;
    }

    HWND fgHwnd = GetForegroundWindow();
    if (!fgHwnd) {
        _wasMouseDown = false;
        _needsFastTimer = false;
        _isTargetActive = false;
        return;
    }

    DWORD fgPid = 0;
    GetWindowThreadProcessId(fgHwnd, &fgPid);
    bool isTargetProcess = IsTargetBrowserProcess(fgPid);

    wchar_t fgClass[64] = {};
    GetClassNameW(fgHwnd, fgClass, 64);
    bool isTaskbarForeground =
        wcscmp(fgClass, L"Shell_TrayWnd") == 0 ||
        wcscmp(fgClass, L"Shell_SecondaryTrayWnd") == 0;

    bool isSecondaryPopupOpen = false;
    bool isTaskbarForegroundActive = false;
    ManagedWindowState* activeState = nullptr;

    bool isFullscreen = false;
    if (isTargetProcess && IsEligibleMainBrowserWindow(fgHwnd, &isFullscreen)) {
        if (isFullscreen) {
            if (ManagedWindowState* fs = FindWindowState(fgHwnd)) {
                ClearRegionIfNeeded(fs);
                fs->inFullscreen = true;
                fs->hasAppliedGeometry = false;
            }
            _wasMouseDown = false;
            _needsFastTimer = false;
            _isTargetActive = false;
            _isInFullscreenWatch = true;
            return;
        }

        activeState = FindWindowState(fgHwnd);
        if (activeState) {
            if (activeState->inFullscreen) {
                activeState->inFullscreen = false;
                activeState->userManuallyResized = false;
                activeState->hasAppliedGeometry = false;
                activeState->dwmMarginsCaptured = false;
                activeState->fullscreenExitedMs = nowMs;
                activeState->adoptedMs = nowMs;
                activeState->lastSetWindowPosMs = nowMs;
                if (IsZoomed(fgHwnd)) {
                    activeState->wasMaximized = true;
                    ShowWindow(fgHwnd, SW_RESTORE);
                }
                InitializeEstimatedDwmMargins(activeState, SafeGetDpiForWindow(fgHwnd));
                if (_settings->hideRoundedCorners) {
                    TrySetCornerPreference(fgHwnd, DWMWCP_DONOTROUND);
                }
            } else if (activeState->userManuallyResized) {
                if (IsZoomed(fgHwnd)) {
                    activeState->userManuallyResized = false;
                    activeState->wasMaximized = true;
                    activeState->adoptedMs = nowMs;
                    activeState->lastSetWindowPosMs = nowMs;
                    activeState->dwmMarginsCaptured = false;
                    activeState->chromeDetected = false;
                    activeState->topDetected = false;
                    activeState->leftDetected = false;
                    activeState->detectAttempts = 0;
                    InitializeEstimatedDwmMargins(activeState, SafeGetDpiForWindow(fgHwnd));
                    ShowWindow(fgHwnd, SW_RESTORE);
                } else {
                    _wasMouseDown = false;
                    _needsFastTimer = false;
                    _isTargetActive = false;
                    return;
                }
            } else if (_wasMouseDown && activeState->hasAppliedGeometry) {
                RECT actualRect = {};
                if (GetWindowRect(fgHwnd, &actualRect) &&
                    !RoughlyEquals(actualRect, activeState->lastAppliedRect, 20)) {
                    activeState->userManuallyResized = true;
                    ClearRegionIfNeeded(activeState);
                    _wasMouseDown = false;
                    _needsFastTimer = false;
                    _isTargetActive = false;
                    return;
                }
            }
        } else if (ShouldAdoptWindow(fgHwnd)) {
            activeState = AdoptWindow(fgHwnd, fgPid);
        }
    } else if (isTargetProcess && _lastManagedHwnd && fgPid == _lastManagedPid) {
        ManagedWindowState* prev = FindWindowState(_lastManagedHwnd);
        if (prev && IsWindow(_lastManagedHwnd) && !IsIconic(_lastManagedHwnd)) {
            activeState = prev;
            isSecondaryPopupOpen = true;
        }
    } else if (isTaskbarForeground && _lastManagedHwnd) {
        ManagedWindowState* prevTb = FindWindowState(_lastManagedHwnd);
        if (prevTb && IsWindow(_lastManagedHwnd) && !IsIconic(_lastManagedHwnd)) {
            activeState = prevTb;
            isTaskbarForegroundActive = true;
        }
    }

    _wasMouseDown = false;

    if (!activeState || activeState->userManuallyResized) {
        _needsFastTimer = false;
        _isTargetActive = false;
        return;
    }

    _isTargetActive = true;
    _lastManagedHwnd = activeState->hwnd;
    _lastManagedPid = activeState->pid;

    UINT currentDpi = SafeGetDpiForWindow(activeState->hwnd);
    if (currentDpi != 0 && currentDpi != activeState->capturedDpi) {
        activeState->dwmMarginsCaptured = false;
        activeState->chromeDetected = false;
        activeState->topDetected = false;
        activeState->leftDetected = false;
        activeState->detectAttempts = 0;
    }

    if (!IsZoomed(activeState->hwnd) &&
        (nowMs - activeState->lastSetWindowPosMs) >= 150ULL &&
        (!activeState->dwmMarginsCaptured || (currentDpi != 0 && currentDpi != activeState->capturedDpi))) {
        TryCaptureStableDwmMargins(activeState, currentDpi);
    }

    MONITORINFO monInfo = {};
    if (!TryGetMonitorInfoForWindow(activeState->hwnd, &monInfo)) {
        return;
    }

    POINT cursor = {};
    if (!GetCursorPos(&cursor)) {
        return;
    }

    RECT work = monInfo.rcWork;
    RECT mon = monInfo.rcMonitor;

    bool isCurrentlyAnimating =
        fabsf(activeState->currentTopProgress - (activeState->targetTopHidden ? 1.0f : 0.0f)) > 0.001f ||
        fabsf(activeState->currentLeftProgress - (activeState->targetLeftHidden ? 1.0f : 0.0f)) > 0.001f;

    // On-demand geometry-pruned UIA inspection (no continuous background DOM polling).
    bool cursorOutsideLeftZone = cursor.x > work.left + _settings->leftExpandedKeepOpenPx;
    if (_settings->autoDetectChromeSize &&
        !activeState->chromeDetected &&
        activeState->detectAttempts < 5 &&
        !isCurrentlyAnimating &&
        !isSecondaryPopupOpen &&
        !(activeState->topDetected && !activeState->leftDetected && !cursorOutsideLeftZone) &&
        (nowMs - activeState->lastSetWindowPosMs) >= 350ULL &&
        (activeState->detectAttempts == 0 || (nowMs - activeState->lastDetectAttemptMs) >= 1500ULL)) {
        activeState->detectAttempts++;
        activeState->lastDetectAttemptMs = nowMs;

        ChromeMetrics cm = _uia.DetectChromeMetrics(activeState->hwnd);
        if (cm.valid) {
            if (cm.hasTop) {
                activeState->lastDetectedTopPx = cm.topPx;
                activeState->topDetected = true;
            }
            if (cm.hasLeft && cursorOutsideLeftZone) {
                activeState->lastDetectedLeftPx = cm.leftPx;
                activeState->leftDetected = true;
            }
            if (cm.hasRight) {
                activeState->lastDetectedRightPx = cm.rightPx;
            }
            if (cm.hasBottom && !activeState->taskbarApproachActive && !isTaskbarForegroundActive) {
                activeState->lastDetectedBottomPx = cm.bottomPx;
            }
            activeState->chromeDetected = activeState->topDetected && activeState->leftDetected;
        }
    }

    int effectiveTopPx = GetEffectiveTopPx(activeState);
    int effectiveLeftPx = GetEffectiveLeftPx(activeState);
    int effectiveRightBleedPx = GetEffectiveRightBleedPx(activeState);
    int effectiveBottomBleedPx = GetEffectiveBottomBleedPx(activeState);

    bool hasValidFocus = (_focusHwnd == activeState->hwnd);
    bool isTopFocused = hasValidFocus && _focusState.isTopChromeFocused;
    bool isLeftFocused = hasValidFocus && _focusState.isLeftChromeFocused;

    bool cursorInMonitorX = cursor.x >= mon.left && cursor.x <= mon.right;
    bool cursorInMonitorY = cursor.y >= mon.top && cursor.y <= mon.bottom;

    // Top bar hover & keep-open state machine.
    if (_settings->autoHideTop && effectiveTopPx > 0) {
        bool triggerTop = (cursorInMonitorX && cursor.y <= work.top + _settings->hoverTriggerPx) ||
                          isTopFocused ||
                          isSecondaryPopupOpen;

        bool keepOpenTop = (cursorInMonitorX && cursor.y <= work.top + effectiveTopPx + _settings->topKeepOpenExtraPx) ||
                           isTopFocused ||
                           isSecondaryPopupOpen;

        if (triggerTop) {
            activeState->targetTopHidden = false;
            activeState->hasTopLeaveTime = false;
        } else if (!activeState->targetTopHidden && keepOpenTop) {
            activeState->hasTopLeaveTime = false;
        } else if (!activeState->targetTopHidden) {
            if (!activeState->hasTopLeaveTime) {
                activeState->hasTopLeaveTime = true;
                activeState->topLeaveMs = nowMs;
            }
            if ((nowMs - activeState->topLeaveMs) >= (ULONGLONG)_settings->hideDelayMs) {
                activeState->targetTopHidden = true;
            }
        }
    } else {
        activeState->targetTopHidden = false;
        activeState->hasTopLeaveTime = false;
    }

    // Left bar (vertical tabs) hover & keep-open state machine.
    if (_settings->autoHideLeft && effectiveLeftPx > 0) {
        bool triggerLeft = (cursorInMonitorY && cursor.x <= work.left + _settings->hoverTriggerPx) ||
                           isLeftFocused;

        int leftKeepZone = effectiveLeftPx + 24;
        if (_settings->leftExpandedKeepOpenPx > leftKeepZone) {
            leftKeepZone = _settings->leftExpandedKeepOpenPx;
        }

        bool keepOpenLeft = (cursorInMonitorY && cursor.x <= work.left + leftKeepZone) ||
                            isLeftFocused ||
                            isSecondaryPopupOpen;

        if (triggerLeft) {
            activeState->targetLeftHidden = false;
            activeState->hasLeftLeaveTime = false;
        } else if (!activeState->targetLeftHidden && keepOpenLeft) {
            activeState->hasLeftLeaveTime = false;
        } else if (!activeState->targetLeftHidden) {
            if (!activeState->hasLeftLeaveTime) {
                activeState->hasLeftLeaveTime = true;
                activeState->leftLeaveMs = nowMs;
            }
            if ((nowMs - activeState->leftLeaveMs) >= (ULONGLONG)_settings->hideDelayMs) {
                activeState->targetLeftHidden = true;
            }
        }
    } else {
        activeState->targetLeftHidden = false;
        activeState->hasLeftLeaveTime = false;
    }

    // Dynamic bottom-edge taskbar approach logic.
    bool taskbarAutoHidden = (work.bottom == mon.bottom);
    if (taskbarAutoHidden) {
        if (isTaskbarForegroundActive || (cursorInMonitorX && cursor.y >= mon.bottom - _settings->taskbarHoverApproachPx)) {
            activeState->taskbarApproachActive = true;
            activeState->hasTaskbarLeaveTime = false;
        } else if (activeState->taskbarApproachActive) {
            if (cursorInMonitorX && cursor.y >= mon.bottom - 64) {
                activeState->hasTaskbarLeaveTime = false;
            } else {
                if (!activeState->hasTaskbarLeaveTime) {
                    activeState->hasTaskbarLeaveTime = true;
                    activeState->taskbarLeaveMs = nowMs;
                }
                if ((nowMs - activeState->taskbarLeaveMs) >= 220ULL) {
                    activeState->taskbarApproachActive = false;
                }
            }
        }
    } else {
        activeState->taskbarApproachActive = false;
        activeState->hasTaskbarLeaveTime = false;
    }

    // Advance slide animation progress.
    ULONGLONG rawDt = nowMs - activeState->lastTickMs;
    if (rawDt < 1ULL) rawDt = 1ULL;
    if (rawDt > 100ULL) rawDt = 100ULL;
    float dtMs = (float)rawDt;
    activeState->lastTickMs = nowMs;

    float desiredTop = activeState->targetTopHidden ? 1.0f : 0.0f;
    float desiredLeft = activeState->targetLeftHidden ? 1.0f : 0.0f;

    if (_settings->smoothAnimation) {
        float dur = (float)(_settings->animationDurationMs < 40 ? 40 : _settings->animationDurationMs);
        float step = dtMs / dur;
        activeState->currentTopProgress = MoveToward(activeState->currentTopProgress, desiredTop, step);
        activeState->currentLeftProgress = MoveToward(activeState->currentLeftProgress, desiredLeft, step);
    } else {
        activeState->currentTopProgress = desiredTop;
        activeState->currentLeftProgress = desiredLeft;
    }

    _needsFastTimer =
        fabsf(activeState->currentTopProgress - desiredTop) > 0.001f ||
        fabsf(activeState->currentLeftProgress - desiredLeft) > 0.001f;

    ApplyWindowGeometry(
        activeState,
        &monInfo,
        effectiveTopPx,
        effectiveLeftPx,
        effectiveRightBleedPx,
        effectiveBottomBleedPx);
}

int AutoHideController::GetEffectiveCornerTrimPx(const ManagedWindowState* st) const {
    if (!_settings->hideRoundedCorners) {
        return 0;
    }
    if (_settings->roundedCornerTrimPx > 0) {
        return _settings->roundedCornerTrimPx;
    }
    UINT dpi = SafeGetDpiForWindow(st->hwnd);
    return (int)lround(3.5 * dpi / 96.0);
}

int AutoHideController::GetEffectiveTopCornerTrimPx(const ManagedWindowState* st) const {
    if (!_settings->hideRoundedCorners || !_settings->hideTopRoundedCorners) {
        return 0;
    }
    if (_settings->roundedCornerTrimPx > 0) {
        return _settings->roundedCornerTrimPx;
    }
    UINT dpi = SafeGetDpiForWindow(st->hwnd);
    return (int)lround(4.0 * dpi / 96.0);
}

int AutoHideController::GetEffectiveLeftCornerTrimPx(const ManagedWindowState* st) const {
    if (!_settings->hideRoundedCorners) {
        return 0;
    }
    if (_settings->roundedCornerTrimPx > 0) {
        return _settings->roundedCornerTrimPx;
    }
    UINT dpi = SafeGetDpiForWindow(st->hwnd);
    return (int)lround(6.0 * dpi / 96.0);
}

int AutoHideController::GetEffectiveTopPx(const ManagedWindowState* st) const {
    if (!_settings->autoHideTop) {
        return 0;
    }

    int baseTop = 0;
    if (!_settings->autoDetectChromeSize && _settings->manualTopOffsetPx > 0) {
        baseTop = _settings->manualTopOffsetPx;
    } else if (st->lastDetectedTopPx > 0) {
        baseTop = st->lastDetectedTopPx;
    } else if (_settings->manualTopOffsetPx > 0) {
        baseTop = _settings->manualTopOffsetPx;
    } else {
        UINT dpi = SafeGetDpiForWindow(st->hwnd);
        baseTop = (int)lround(44.0 * dpi / 96.0);
    }

    return baseTop + GetEffectiveTopCornerTrimPx(st);
}

int AutoHideController::GetEffectiveLeftPx(const ManagedWindowState* st) const {
    if (!_settings->autoHideLeft) {
        return 0;
    }

    int baseLeft = 0;
    if (!_settings->autoDetectChromeSize && _settings->manualLeftOffsetPx > 0) {
        baseLeft = _settings->manualLeftOffsetPx;
    } else if (st->lastDetectedLeftPx > 0) {
        baseLeft = st->lastDetectedLeftPx;
    } else {
        baseLeft = _settings->manualLeftOffsetPx;
    }

    return baseLeft > 0 ? (baseLeft + GetEffectiveLeftCornerTrimPx(st)) : 0;
}

int AutoHideController::GetEffectiveRightBleedPx(const ManagedWindowState* st) const {
    int baseRight = 0;
    if (!_settings->hideEdgeBorders) {
        baseRight = 0;
    } else if (!_settings->autoDetectChromeSize) {
        baseRight = _settings->minRightBorderBleedPx;
    } else {
        baseRight = st->lastDetectedRightPx > _settings->minRightBorderBleedPx
                        ? st->lastDetectedRightPx
                        : _settings->minRightBorderBleedPx;
    }
    return baseRight + GetEffectiveCornerTrimPx(st);
}

int AutoHideController::GetEffectiveBottomBleedPx(const ManagedWindowState* st) const {
    int baseBleed = 0;
    if (!_settings->hideEdgeBorders) {
        baseBleed = 0;
    } else if (!_settings->autoDetectChromeSize) {
        baseBleed = _settings->minBottomBorderBleedPx;
    } else {
        baseBleed = st->lastDetectedBottomPx > _settings->minBottomBorderBleedPx
                        ? st->lastDetectedBottomPx
                        : _settings->minBottomBorderBleedPx;
    }
    return baseBleed + GetEffectiveCornerTrimPx(st);
}

void AutoHideController::ApplyWindowGeometry(
    ManagedWindowState* st,
    const MONITORINFO* monInfo,
    int effectiveTopPx,
    int effectiveLeftPx,
    int effectiveRightBleedPx,
    int effectiveBottomBleedPx) {
    float topCurve = st->targetTopHidden
                         ? EaseOutCubic(st->currentTopProgress)
                         : 1.0f - EaseOutCubic(1.0f - st->currentTopProgress);

    float leftCurve = st->targetLeftHidden
                          ? EaseOutCubic(st->currentLeftProgress)
                          : 1.0f - EaseOutCubic(1.0f - st->currentLeftProgress);

    int hideTop = (int)lround((double)effectiveTopPx * topCurve);
    int hideLeft = (int)lround((double)effectiveLeftPx * leftCurve);

    RECT work = monInfo->rcWork;
    RECT mon = monInfo->rcMonitor;

    int visBottom;
    if (work.bottom == mon.bottom) {
        int margin = _settings->bottomTaskbarMarginPx < 1 ? 1 : _settings->bottomTaskbarMarginPx;
        visBottom = st->taskbarApproachActive
                        ? (mon.bottom - margin)
                        : (mon.bottom + effectiveBottomBleedPx);
    } else {
        visBottom = work.bottom + effectiveBottomBleedPx;
    }

    int visLeft = work.left - hideLeft;
    int visTop = work.top - hideTop;
    int visRight = work.right + effectiveRightBleedPx;

    int winX = visLeft - st->frameLeft;
    int winY = visTop - st->frameTop;
    int winW = (visRight - visLeft) + st->frameLeft + st->frameRight;
    int winH = (visBottom - visTop) + st->frameTop + st->frameBottom;

    RECT targetRect = {winX, winY, winX + winW, winY + winH};

    bool needPosUpdate = !st->hasAppliedGeometry || !RoughlyEquals(targetRect, st->lastAppliedRect, 0);
    if (!needPosUpdate && st->fullscreenExitedMs != 0 && (GetTickCount64() - st->fullscreenExitedMs) < 600ULL) {
        RECT actualRect = {};
        if (GetWindowRect(st->hwnd, &actualRect) && !RoughlyEquals(actualRect, targetRect, 0)) {
            needPosUpdate = true;
        }
    }

    if (needPosUpdate) {
        SetWindowPos(
            st->hwnd,
            nullptr,
            winX,
            winY,
            winW,
            winH,
            SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSENDCHANGING);

        st->lastSetWindowPosMs = GetTickCount64();
        st->lastAppliedRect = targetRect;
        st->hasAppliedGeometry = true;
    }

    int monitorCount = GetSystemMetrics(SM_CMONITORS);
    if (monitorCount > 1 &&
        (hideTop > 0 || hideLeft > 0 || effectiveRightBleedPx > 0 || effectiveBottomBleedPx > 0)) {
        int rgnLeft = work.left - winX;
        int rgnTop = work.top - winY;
        int rgnRight = work.right - winX;
        int rgnBottom = (visBottom < work.bottom ? visBottom : work.bottom) - winY;

        HRGN hRgn = CreateRectRgn(rgnLeft, rgnTop, rgnRight, rgnBottom);
        if (hRgn) {
            if (SetWindowRgn(st->hwnd, hRgn, TRUE) == 0) {
                DeleteObject(hRgn);
            } else {
                st->hasRegionApplied = true;
            }
        }
    } else {
        ClearRegionIfNeeded(st);
    }
}

void AutoHideController::RestoreWindow(ManagedWindowState* st) {
    if (!IsWindow(st->hwnd)) {
        return;
    }

    ClearRegionIfNeeded(st);
    TrySetCornerPreference(st->hwnd, DWMWCP_DEFAULT);

    if (st->inFullscreen) {
        return;
    }

    if (st->wasMaximized) {
        MONITORINFO monInfo = {};
        if (TryGetMonitorInfoForWindow(st->hwnd, &monInfo)) {
            RECT work = monInfo.rcWork;
            SetWindowPos(
                st->hwnd,
                nullptr,
                work.left - st->frameLeft,
                work.top - st->frameTop,
                (work.right - work.left) + st->frameLeft + st->frameRight,
                (work.bottom - work.top) + st->frameTop + st->frameBottom,
                SWP_NOZORDER | SWP_NOACTIVATE);
        }
        ShowWindow(st->hwnd, SW_MAXIMIZE);
    } else {
        int w = st->originalRect.right - st->originalRect.left;
        int h = st->originalRect.bottom - st->originalRect.top;
        if (w > 100 && h > 100) {
            SetWindowPos(
                st->hwnd,
                nullptr,
                st->originalRect.left,
                st->originalRect.top,
                w,
                h,
                SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
}
