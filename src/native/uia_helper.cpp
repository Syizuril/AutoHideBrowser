#include "uia_helper.h"
#include <dwmapi.h>
#include <uiautomation.h>
#include <math.h>

static const CLSID LOCAL_CLSID_CUIAutomation =
    {0xFF48DBA4, 0x60EF, 0x4201, {0xAA, 0x87, 0x54, 0x10, 0x3E, 0xEF, 0x59, 0x4E}};
static const IID LOCAL_IID_IUIAutomation =
    {0x30CBE57D, 0xD9D0, 0x452A, {0xAB, 0x13, 0x7A, 0xC5, 0xAC, 0x48, 0x25, 0xEE}};

static bool GetLiveFrame(HWND hwnd, RECT* outRect) {
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, outRect, sizeof(RECT)))) {
        return true;
    }
    return GetWindowRect(hwnd, outRect) != FALSE;
}

static bool RectsEqual(const RECT& a, const RECT& b) {
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

static bool IsContainerControlType(CONTROLTYPEID ct) {
    return ct == UIA_WindowControlTypeId ||
           ct == UIA_PaneControlTypeId ||
           ct == UIA_GroupControlTypeId ||
           ct == UIA_CustomControlTypeId;
}

static void FindMainDocumentDfs(
    IUIAutomationTreeWalker* walker,
    IUIAutomationElement* elem,
    int depth,
    double frameWidth,
    double frameHeight,
    int* visited,
    double* bestArea,
    RECT* bestRect,
    bool* foundDoc) {
    if (!elem || depth > 24 || *visited >= 300) {
        return;
    }
    (*visited)++;

    CONTROLTYPEID ct = 0;
    if (FAILED(elem->get_CurrentControlType(&ct))) {
        return;
    }

    RECT r = {};
    bool hasRect = SUCCEEDED(elem->get_CurrentBoundingRectangle(&r));
    double w = hasRect ? (double)(r.right - r.left) : 0.0;
    double h = hasRect ? (double)(r.bottom - r.top) : 0.0;

    if (ct == UIA_DocumentControlTypeId) {
        if (hasRect && w >= frameWidth * 0.45 && h >= frameHeight * 0.45) {
            double area = w * h;
            if (area > *bestArea) {
                *bestArea = area;
                *bestRect = r;
                *foundDoc = true;
            }
        }
        return;
    }

    if (depth > 0) {
        if (!IsContainerControlType(ct)) {
            return;
        }
        if (hasRect && w > 0.0 && h > 0.0 && (w < frameWidth * 0.45 || h < frameHeight * 0.45)) {
            return;
        }
    }

    IUIAutomationElement* child = nullptr;
    if (SUCCEEDED(walker->GetFirstChildElement(elem, &child)) && child) {
        while (child) {
            FindMainDocumentDfs(walker, child, depth + 1, frameWidth, frameHeight, visited, bestArea, bestRect, foundDoc);
            IUIAutomationElement* next = nullptr;
            if (FAILED(walker->GetNextSiblingElement(child, &next))) {
                next = nullptr;
            }
            child->Release();
            child = next;
            if (*visited >= 300) {
                if (child) child->Release();
                break;
            }
        }
    }
}

static bool IsChromeControlType(CONTROLTYPEID ct) {
    return ct == UIA_EditControlTypeId ||
           ct == UIA_ComboBoxControlTypeId ||
           ct == UIA_MenuItemControlTypeId ||
           ct == UIA_MenuControlTypeId ||
           ct == UIA_TabItemControlTypeId ||
           ct == UIA_ButtonControlTypeId ||
           ct == UIA_ToolBarControlTypeId;
}

static bool IsInsideDocument(IUIAutomationTreeWalker* walker, IUIAutomationElement* startElem) {
    if (!walker || !startElem) {
        return false;
    }

    IUIAutomationElement* current = startElem;
    current->AddRef();

    for (int depth = 0; depth < 14; ++depth) {
        IUIAutomationElement* parent = nullptr;
        HRESULT hr = walker->GetParentElement(current, &parent);
        current->Release();
        if (FAILED(hr) || !parent) {
            return false;
        }

        CONTROLTYPEID ct = 0;
        if (SUCCEEDED(parent->get_CurrentControlType(&ct)) && ct == UIA_DocumentControlTypeId) {
            parent->Release();
            return true;
        }
        current = parent;
    }

    current->Release();
    return false;
}

UiaHelper::UiaHelper() : _unused(nullptr), _uia(nullptr), _walker(nullptr) {}

UiaHelper::~UiaHelper() {
    Shutdown();
}

bool UiaHelper::Init() {
    if (_uia) {
        return true;
    }

    IUIAutomation* uia = nullptr;
    HRESULT hr = CoCreateInstance(
        LOCAL_CLSID_CUIAutomation,
        nullptr,
        CLSCTX_INPROC_SERVER,
        LOCAL_IID_IUIAutomation,
        reinterpret_cast<void**>(&uia));

    if (FAILED(hr) || !uia) {
        return false;
    }

    IUIAutomationTreeWalker* walker = nullptr;
    hr = uia->get_ControlViewWalker(&walker);
    if (FAILED(hr) || !walker) {
        uia->Release();
        return false;
    }

    _uia = uia;
    _walker = walker;
    return true;
}

void UiaHelper::Shutdown() {
    if (_walker) {
        static_cast<IUIAutomationTreeWalker*>(_walker)->Release();
        _walker = nullptr;
    }
    if (_uia) {
        static_cast<IUIAutomation*>(_uia)->Release();
        _uia = nullptr;
    }
}

ChromeMetrics UiaHelper::DetectChromeMetrics(HWND hwnd) {
    ChromeMetrics m = {};
    if (!_uia && !Init()) {
        return m;
    }

    IUIAutomation* uia = static_cast<IUIAutomation*>(_uia);
    IUIAutomationTreeWalker* walker = static_cast<IUIAutomationTreeWalker*>(_walker);
    if (!uia || !walker || !IsWindow(hwnd)) {
        return m;
    }

    RECT frameBefore = {};
    if (!GetLiveFrame(hwnd, &frameBefore)) {
        return m;
    }

    IUIAutomationElement* root = nullptr;
    if (FAILED(uia->ElementFromHandle(hwnd, &root)) || !root) {
        return m;
    }

    double frameWidth = (double)(frameBefore.right - frameBefore.left);
    double frameHeight = (double)(frameBefore.bottom - frameBefore.top);
    if (frameWidth < 1.0) frameWidth = 1.0;
    if (frameHeight < 1.0) frameHeight = 1.0;

    int visited = 0;
    double bestArea = 0.0;
    RECT bestRect = {};
    bool foundDoc = false;

    // Geometry-pruned DFS over container nodes up to depth 24; never descends into Document elements (DOM).
    FindMainDocumentDfs(walker, root, 0, frameWidth, frameHeight, &visited, &bestArea, &bestRect, &foundDoc);
    root->Release();

    if (!foundDoc) {
        return m;
    }

    RECT frameAfter = {};
    if (!GetLiveFrame(hwnd, &frameAfter) || !RectsEqual(frameBefore, frameAfter)) {
        // Discard torn read if the window moved during inspection.
        return m;
    }

    m.valid = true;

    int topChrome = bestRect.top - frameBefore.top;
    if (topChrome >= 28 && topChrome <= 260) {
        m.hasTop = true;
        m.topPx = topChrome;
    }

    int leftChrome = bestRect.left - frameBefore.left;
    if (leftChrome >= 0 && leftChrome < 14) {
        m.hasLeft = true;
        m.leftPx = 0;
    } else if (leftChrome >= 14 && leftChrome <= 120) {
        m.hasLeft = true;
        m.leftPx = leftChrome;
    }

    int rightChrome = frameBefore.right - bestRect.right;
    if (rightChrome >= 0 && rightChrome <= 24) {
        m.hasRight = true;
        m.rightPx = rightChrome;
    }

    int bottomChrome = frameBefore.bottom - bestRect.bottom;
    if (bottomChrome >= 0 && bottomChrome <= 24) {
        m.hasBottom = true;
        m.bottomPx = bottomChrome;
    }

    return m;
}

FocusState UiaHelper::CheckChromeFocus(HWND hwnd, DWORD pid) {
    FocusState fs = {};
    if ((!_uia && !Init()) || pid == 0 || !IsWindow(hwnd)) {
        return fs;
    }

    IUIAutomation* uia = static_cast<IUIAutomation*>(_uia);
    IUIAutomationTreeWalker* walker = static_cast<IUIAutomationTreeWalker*>(_walker);
    if (!uia || !walker) {
        return fs;
    }

    IUIAutomationElement* focused = nullptr;
    if (FAILED(uia->GetFocusedElement(&focused)) || !focused) {
        return fs;
    }

    int focusedPid = 0;
    if (SUCCEEDED(focused->get_CurrentProcessId(&focusedPid)) && (DWORD)focusedPid == pid) {
        CONTROLTYPEID ct = 0;
        if (SUCCEEDED(focused->get_CurrentControlType(&ct)) && IsChromeControlType(ct)) {
            if (!IsInsideDocument(walker, focused)) {
                fs.isChromeFocused = true;

                RECT frame = {};
                GetLiveFrame(hwnd, &frame);
                RECT fRect = {};
                if (ct == UIA_TabItemControlTypeId &&
                    SUCCEEDED(focused->get_CurrentBoundingRectangle(&fRect)) &&
                    fRect.left < frame.left + 320) {
                    fs.isLeftChromeFocused = true;
                } else {
                    fs.isTopChromeFocused = true;
                }
            }
        }
    }

    focused->Release();
    return fs;
}
