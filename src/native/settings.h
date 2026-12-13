#pragma once

#include <windows.h>

struct AppSettings {
    bool enabled;
    bool autoHideTop;
    bool autoHideLeft;
    bool hideEdgeBorders;
    bool hideRoundedCorners;
    bool hideTopRoundedCorners;
    bool smoothAnimation;
    bool autoDetectChromeSize;
    int animationDurationMs;
    int manualTopOffsetPx;
    int manualLeftOffsetPx;
    int roundedCornerTrimPx;
    int minRightBorderBleedPx;
    int minBottomBorderBleedPx;
    int taskbarHoverApproachPx;
    int hoverTriggerPx;
    int hideDelayMs;
    int topKeepOpenExtraPx;
    int leftExpandedKeepOpenPx;
    int bottomTaskbarMarginPx;
    wchar_t targetProcesses[256];
};

void InitDefaultSettings(AppSettings* s);
void NormalizeSettings(AppSettings* s);
void LoadSettings(AppSettings* s);
void SaveSettings(const AppSettings* s);
bool IsProcessTarget(const AppSettings* s, const wchar_t* procName);
