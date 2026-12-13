#include "settings.h"
#include <wchar.h>

static int ClampInt(int val, int minVal, int maxVal) {
    if (val < minVal) return minVal;
    if (val > maxVal) return maxVal;
    return val;
}

static bool GetSettingsFilePath(wchar_t* outPath, size_t maxChars) {
    wchar_t appData[MAX_PATH] = {};
    DWORD len = GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);
    if (len == 0 || len >= MAX_PATH - 40) {
        return false;
    }

    wchar_t dirPath[MAX_PATH] = {};
    _snwprintf(dirPath, MAX_PATH - 1, L"%s\\AutoHideBrowser", appData);
    CreateDirectoryW(dirPath, nullptr);

    _snwprintf(outPath, maxChars - 1, L"%s\\settings.ini", dirPath);
    outPath[maxChars - 1] = L'\0';
    return true;
}

static void WriteIntIni(const wchar_t* path, const wchar_t* key, int val) {
    wchar_t buf[32];
    _snwprintf(buf, 31, L"%d", val);
    buf[31] = L'\0';
    WritePrivateProfileStringW(L"Settings", key, buf, path);
}

void InitDefaultSettings(AppSettings* s) {
    s->enabled = true;
    s->autoHideTop = true;
    s->autoHideLeft = true;
    s->hideEdgeBorders = true;
    s->hideRoundedCorners = true;
    s->hideTopRoundedCorners = true;
    s->smoothAnimation = true;
    s->autoDetectChromeSize = true;
    s->animationDurationMs = 140;
    s->manualTopOffsetPx = 0;
    s->manualLeftOffsetPx = 0;
    s->roundedCornerTrimPx = 0;
    s->minRightBorderBleedPx = 2;
    s->minBottomBorderBleedPx = 2;
    s->taskbarHoverApproachPx = 8;
    s->hoverTriggerPx = 3;
    s->hideDelayMs = 350;
    s->topKeepOpenExtraPx = 28;
    s->leftExpandedKeepOpenPx = 280;
    s->bottomTaskbarMarginPx = 2;
    wcscpy_s(s->targetProcesses, 256, L"msedge");
}

void NormalizeSettings(AppSettings* s) {
    s->animationDurationMs = ClampInt(s->animationDurationMs, 40, 600);
    s->manualTopOffsetPx = ClampInt(s->manualTopOffsetPx, 0, 300);
    s->manualLeftOffsetPx = ClampInt(s->manualLeftOffsetPx, 0, 200);
    s->roundedCornerTrimPx = ClampInt(s->roundedCornerTrimPx, 0, 24);
    s->minRightBorderBleedPx = ClampInt(s->minRightBorderBleedPx, 0, 40);
    s->minBottomBorderBleedPx = ClampInt(s->minBottomBorderBleedPx, 0, 40);
    s->taskbarHoverApproachPx = ClampInt(s->taskbarHoverApproachPx, 2, 24);
    s->hoverTriggerPx = ClampInt(s->hoverTriggerPx, 1, 24);
    s->hideDelayMs = ClampInt(s->hideDelayMs, 50, 3000);
    s->topKeepOpenExtraPx = ClampInt(s->topKeepOpenExtraPx, 0, 150);
    s->leftExpandedKeepOpenPx = ClampInt(s->leftExpandedKeepOpenPx, 120, 600);
    s->bottomTaskbarMarginPx = ClampInt(s->bottomTaskbarMarginPx, 0, 24);

    // Check if targetProcesses has any non-whitespace character.
    bool hasAny = false;
    for (int i = 0; s->targetProcesses[i] != L'\0'; ++i) {
        if (s->targetProcesses[i] != L' ' && s->targetProcesses[i] != L'\t' && s->targetProcesses[i] != L',') {
            hasAny = true;
            break;
        }
    }
    if (!hasAny) {
        wcscpy_s(s->targetProcesses, 256, L"msedge");
    }
}

void LoadSettings(AppSettings* s) {
    InitDefaultSettings(s);

    wchar_t path[MAX_PATH] = {};
    if (!GetSettingsFilePath(path, MAX_PATH)) {
        return;
    }

    DWORD attrs = GetFileAttributesW(path);
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        SaveSettings(s);
        return;
    }

    s->enabled = GetPrivateProfileIntW(L"Settings", L"Enabled", 1, path) != 0;
    s->autoHideTop = GetPrivateProfileIntW(L"Settings", L"AutoHideTop", 1, path) != 0;
    s->autoHideLeft = GetPrivateProfileIntW(L"Settings", L"AutoHideLeft", 1, path) != 0;
    s->hideEdgeBorders = GetPrivateProfileIntW(L"Settings", L"HideEdgeBorders", 1, path) != 0;
    s->hideRoundedCorners = GetPrivateProfileIntW(L"Settings", L"HideRoundedCorners", 1, path) != 0;
    s->hideTopRoundedCorners = GetPrivateProfileIntW(L"Settings", L"HideTopRoundedCorners", 1, path) != 0;
    s->smoothAnimation = GetPrivateProfileIntW(L"Settings", L"SmoothAnimation", 1, path) != 0;
    s->autoDetectChromeSize = GetPrivateProfileIntW(L"Settings", L"AutoDetectChromeSize", 1, path) != 0;

    s->animationDurationMs = (int)GetPrivateProfileIntW(L"Settings", L"AnimationDurationMs", 140, path);
    s->manualTopOffsetPx = (int)GetPrivateProfileIntW(L"Settings", L"ManualTopOffsetPx", 0, path);
    s->manualLeftOffsetPx = (int)GetPrivateProfileIntW(L"Settings", L"ManualLeftOffsetPx", 0, path);
    s->roundedCornerTrimPx = (int)GetPrivateProfileIntW(L"Settings", L"RoundedCornerTrimPx", 0, path);
    s->minRightBorderBleedPx = (int)GetPrivateProfileIntW(L"Settings", L"MinRightBorderBleedPx", 2, path);
    s->minBottomBorderBleedPx = (int)GetPrivateProfileIntW(L"Settings", L"MinBottomBorderBleedPx", 2, path);
    s->taskbarHoverApproachPx = (int)GetPrivateProfileIntW(L"Settings", L"TaskbarHoverApproachPx", 8, path);
    s->hoverTriggerPx = (int)GetPrivateProfileIntW(L"Settings", L"HoverTriggerPx", 3, path);
    s->hideDelayMs = (int)GetPrivateProfileIntW(L"Settings", L"HideDelayMs", 350, path);
    s->topKeepOpenExtraPx = (int)GetPrivateProfileIntW(L"Settings", L"TopKeepOpenExtraPx", 28, path);
    s->leftExpandedKeepOpenPx = (int)GetPrivateProfileIntW(L"Settings", L"LeftExpandedKeepOpenPx", 280, path);
    s->bottomTaskbarMarginPx = (int)GetPrivateProfileIntW(L"Settings", L"BottomTaskbarMarginPx", 2, path);

    GetPrivateProfileStringW(L"Settings", L"TargetProcesses", L"msedge", s->targetProcesses, 256, path);
    NormalizeSettings(s);
}

void SaveSettings(const AppSettings* s) {
    AppSettings copy = *s;
    NormalizeSettings(&copy);

    wchar_t path[MAX_PATH] = {};
    if (!GetSettingsFilePath(path, MAX_PATH)) {
        return;
    }

    WriteIntIni(path, L"Enabled", copy.enabled ? 1 : 0);
    WriteIntIni(path, L"AutoHideTop", copy.autoHideTop ? 1 : 0);
    WriteIntIni(path, L"AutoHideLeft", copy.autoHideLeft ? 1 : 0);
    WriteIntIni(path, L"HideEdgeBorders", copy.hideEdgeBorders ? 1 : 0);
    WriteIntIni(path, L"HideRoundedCorners", copy.hideRoundedCorners ? 1 : 0);
    WriteIntIni(path, L"HideTopRoundedCorners", copy.hideTopRoundedCorners ? 1 : 0);
    WriteIntIni(path, L"SmoothAnimation", copy.smoothAnimation ? 1 : 0);
    WriteIntIni(path, L"AutoDetectChromeSize", copy.autoDetectChromeSize ? 1 : 0);

    WriteIntIni(path, L"AnimationDurationMs", copy.animationDurationMs);
    WriteIntIni(path, L"ManualTopOffsetPx", copy.manualTopOffsetPx);
    WriteIntIni(path, L"ManualLeftOffsetPx", copy.manualLeftOffsetPx);
    WriteIntIni(path, L"RoundedCornerTrimPx", copy.roundedCornerTrimPx);
    WriteIntIni(path, L"MinRightBorderBleedPx", copy.minRightBorderBleedPx);
    WriteIntIni(path, L"MinBottomBorderBleedPx", copy.minBottomBorderBleedPx);
    WriteIntIni(path, L"TaskbarHoverApproachPx", copy.taskbarHoverApproachPx);
    WriteIntIni(path, L"HoverTriggerPx", copy.hoverTriggerPx);
    WriteIntIni(path, L"HideDelayMs", copy.hideDelayMs);
    WriteIntIni(path, L"TopKeepOpenExtraPx", copy.topKeepOpenExtraPx);
    WriteIntIni(path, L"LeftExpandedKeepOpenPx", copy.leftExpandedKeepOpenPx);
    WriteIntIni(path, L"BottomTaskbarMarginPx", copy.bottomTaskbarMarginPx);
    WritePrivateProfileStringW(L"Settings", L"TargetProcesses", copy.targetProcesses, path);
}

bool IsProcessTarget(const AppSettings* s, const wchar_t* procName) {
    if (!procName || procName[0] == L'\0') {
        return false;
    }

    // Strip optional .exe from procName into local buffer.
    wchar_t cleanProc[128];
    wcsncpy_s(cleanProc, 128, procName, _TRUNCATE);
    size_t plen = wcslen(cleanProc);
    if (plen > 4 && _wcsicmp(cleanProc + plen - 4, L".exe") == 0) {
        cleanProc[plen - 4] = L'\0';
    }

    const wchar_t* p = s->targetProcesses;
    while (*p != L'\0') {
        while (*p == L' ' || *p == L'\t' || *p == L',') {
            ++p;
        }
        if (*p == L'\0') break;

        wchar_t token[128];
        int len = 0;
        while (*p != L'\0' && *p != L',' && len < 127) {
            token[len++] = *p++;
        }
        while (len > 0 && (token[len - 1] == L' ' || token[len - 1] == L'\t')) {
            --len;
        }
        token[len] = L'\0';

        if (len > 4 && _wcsicmp(token + len - 4, L".exe") == 0) {
            token[len - 4] = L'\0';
        }

        if (token[0] != L'\0' && _wcsicmp(token, cleanProc) == 0) {
            return true;
        }
    }

    return false;
}
