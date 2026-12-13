#pragma once

#include "settings.h"
#include <windows.h>

#define WM_APP_SETTINGS_SAVED (WM_APP + 10)

void ShowSettingsDialog(
    HINSTANCE hInst,
    HWND ownerHwnd,
    AppSettings* settings,
    bool hasTop, int liveTop,
    bool hasLeft, int liveLeft,
    bool hasRight, int liveRight,
    bool hasBottom, int liveBottom);

HWND GetOpenSettingsWindow();
