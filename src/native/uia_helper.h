#pragma once

#include <windows.h>

struct ChromeMetrics {
    bool valid;
    bool hasTop;
    bool hasLeft;
    bool hasRight;
    bool hasBottom;
    int topPx;
    int leftPx;
    int rightPx;
    int bottomPx;
};

struct FocusState {
    bool isChromeFocused;
    bool isTopChromeFocused;
    bool isLeftChromeFocused;
};

class UiaHelper {
public:
    UiaHelper();
    ~UiaHelper();

    bool Init();
    void Shutdown();

    ChromeMetrics DetectChromeMetrics(HWND hwnd);
    FocusState CheckChromeFocus(HWND hwnd, DWORD pid);

private:
    struct Impl;
    Impl* _unused;
    void* _uia;
    void* _walker;
};
