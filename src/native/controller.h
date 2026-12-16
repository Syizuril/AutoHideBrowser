#pragma once

#include "settings.h"
#include "uia_helper.h"
#include <windows.h>

struct ManagedWindowState {
    bool inUse;
    HWND hwnd;
    DWORD pid;
    bool wasMaximized;
    RECT originalRect;
    int lastDetectedTopPx;
    int lastDetectedLeftPx;
    int lastDetectedRightPx;
    int lastDetectedBottomPx;
    float currentTopProgress;
    float currentLeftProgress;
    bool targetTopHidden;
    bool targetLeftHidden;
    bool hasTopLeaveTime;
    bool hasLeftLeaveTime;
    ULONGLONG topLeaveMs;
    ULONGLONG leftLeaveMs;
    bool taskbarApproachActive;
    bool hasTaskbarLeaveTime;
    ULONGLONG taskbarLeaveMs;
    bool userManuallyResized;
    bool inFullscreen;
    ULONGLONG fullscreenExitedMs;
    RECT lastAppliedRect;
    bool hasAppliedGeometry;
    int frameLeft;
    int frameTop;
    int frameRight;
    int frameBottom;
    bool hasRegionApplied;
    ULONGLONG lastTickMs;
    ULONGLONG adoptedMs;
    ULONGLONG lastSetWindowPosMs;
    bool dwmMarginsCaptured;
    UINT capturedDpi;
    bool chromeDetected;
    bool topDetected;
    bool leftDetected;
    int detectAttempts;
    ULONGLONG lastDetectAttemptMs;
};

class AutoHideController {
public:
    explicit AutoHideController(AppSettings* settings);
    ~AutoHideController();

    void Tick();
    void OnFocusChanged();
    void OnSettingsChanged();
    void ReattachAll();
    void ForceRedetect();
    void RestoreAllWindows();

    bool NeedsFastTimer() const { return _needsFastTimer; }
    bool IsTargetActive() const { return _isTargetActive; }
    bool IsInFullscreenWatch() const { return _isInFullscreenWatch; }

    bool GetLiveDetectedTop(int* outVal) const;
    bool GetLiveDetectedLeft(int* outVal) const;
    bool GetLiveDetectedRight(int* outVal) const;
    bool GetLiveDetectedBottom(int* outVal) const;

private:
    static const int MAX_WINDOWS = 16;
    static const int MAX_PID_CACHE = 16;

    struct PidCacheEntry {
        DWORD pid;
        wchar_t name[64];
    };

    AppSettings* _settings;
    UiaHelper _uia;
    ManagedWindowState _windows[MAX_WINDOWS];
    PidCacheEntry _pidCache[MAX_PID_CACHE];
    int _pidCacheCount;
    ULONGLONG _lastPidCacheClearMs;

    HWND _lastManagedHwnd;
    DWORD _lastManagedPid;
    FocusState _focusState;
    HWND _focusHwnd;

    bool _wasMouseDown;
    bool _needsFastTimer;
    bool _isTargetActive;
    bool _isInFullscreenWatch;

    ManagedWindowState* FindWindowState(HWND hwnd);
    const ManagedWindowState* FindWindowStateConst(HWND hwnd) const;
    ManagedWindowState* AdoptWindow(HWND hwnd, DWORD pid);
    void PruneClosedWindows();
    bool IsTargetBrowserProcess(DWORD pid);

    int GetEffectiveCornerTrimPx(const ManagedWindowState* st) const;
    int GetEffectiveTopCornerTrimPx(const ManagedWindowState* st) const;
    int GetEffectiveLeftCornerTrimPx(const ManagedWindowState* st) const;
    int GetEffectiveTopPx(const ManagedWindowState* st) const;
    int GetEffectiveLeftPx(const ManagedWindowState* st) const;
    int GetEffectiveRightBleedPx(const ManagedWindowState* st) const;
    int GetEffectiveBottomBleedPx(const ManagedWindowState* st) const;

    void ApplyWindowGeometry(
        ManagedWindowState* st,
        const MONITORINFO* monInfo,
        int effectiveTopPx,
        int effectiveLeftPx,
        int effectiveRightBleedPx,
        int effectiveBottomBleedPx);

    static void RestoreWindow(ManagedWindowState* st);
};
