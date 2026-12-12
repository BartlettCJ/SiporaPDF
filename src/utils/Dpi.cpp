/* Copyright 2024 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "utils/BaseUtil.h"
#include "utils/Dpi.h"
#include "utils/WinDynCalls.h"
#include "utils/ScopedWin.h"

/* Info from https://code.msdn.microsoft.com/DPI-Tutorial-sample-64134744

DPI Unaware: virtualized to 96 DPI and scaled by the system for the DPI of the monitor where shown

System DPI Aware:
 These apps render themselves according to the DPI of the display where they
 are launched, and they expect that scaling to remain constant for all displays on the system.
 These apps are scaled up or down when moved to a display with a different DPI from the system DPI.

Per-Monitor DPI Aware:
 These apps render themselves for any DPI, and re-render when the DPI changes
 (as indicated by the WM_DPICHANGED window message).
*/

#include <shellscalingapi.h>

// get uncached dpi
int DpiGetForHwnd(HWND hwnd) {
    // GetDpiForWindow() returns defult 96 DPI for desktop window
    // (most likely desktop has DPI_AWARENESS set to UNAWARE)
    if (!hwnd || (hwnd == HWND_DESKTOP) || (hwnd == GetDesktopWindow())) {
        goto GetGlobalDpi;
    }

    if (DynGetDpiForWindow) {
        uint dpi = DynGetDpiForWindow(hwnd);
        // returns 0 for HWND_DESKTOP
        if (dpi > 0) {
            ReportIf(dpi < 72);
            return (int)dpi;
        }
    }

#if 0
    // TODO: only available in 8.1
    uint dpiX = 96, dpiY = 96;
    HMONITOR h = MonitorFromWindow(hwnd, 0);
    if (h != nullptr) {
        HRESULT hr = GetDpiForMonitor(h, MDT_EFFECTIVE_DPI, &dpiX, &dpiY);
        if (hr == S_OK) {
            return (int)dpiX;
        }
    }
#endif
GetGlobalDpi:
    ScopedGetDC dc(hwnd);
    int dpi = GetDeviceCaps(dc, LOGPIXELSX);
    return dpi;
}

// Set by ScopedDpiOverride while a window lays out its content for the scale it is about to have.
static HWND gDpiOverrideHwnd = nullptr;
static int gDpiOverrideDpi = 0;
static int gDpiOverridePercent = 0;

// The overridden window and its child controls.
static bool IsDpiOverridden(HWND hwnd) {
    return gDpiOverrideHwnd && hwnd && (hwnd == gDpiOverrideHwnd || GetAncestor(hwnd, GA_ROOT) == gDpiOverrideHwnd);
}

int DpiGet(HWND hwnd) {
    if (IsDpiOverridden(hwnd)) {
        return gDpiOverrideDpi;
    }
    int dpi = DpiGetForHwnd(hwnd);
    dpi = RoundUp(dpi, 4);
    return dpi;
}

static int gUltraDpiScalePercent = 100;

void SetUltraDpiScale(int percent) {
    gUltraDpiScalePercent = percent == 0 ? 0 : std::clamp(percent, 75, 250);
}

// The UI scale for a window at `dpi` on `hmonitor`.
static int GetUltraDpiScaleFor(HMONITOR hmonitor, int dpi) {
    if (gUltraDpiScalePercent) {
        return gUltraDpiScalePercent;
    }
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    if (!GetMonitorInfoW(hmonitor, &monitor)) {
        return 100;
    }
    const int width = monitor.rcMonitor.right - monitor.rcMonitor.left;
    const int height = monitor.rcMonitor.bottom - monitor.rcMonitor.top;
    if (std::max(width, height) < 3200 || std::min(width, height) < 1800) {
        return 100;
    }
    if (dpi >= 216) {
        return 100;
    }
    return dpi >= 144 ? 125 : 150;
}

int GetUltraDpiScale(HWND hwnd) {
    if (gUltraDpiScalePercent) {
        return gUltraDpiScalePercent;
    }
    if (IsDpiOverridden(hwnd)) {
        return gDpiOverridePercent;
    }
    if (!hwnd) {
        hwnd = GetActiveWindow();
    }
    return GetUltraDpiScaleFor(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), DpiGet(hwnd));
}

struct MonitorForDpiSearch {
    HRESULT(WINAPI* getDpiForMonitor)(HMONITOR, int, UINT*, UINT*) = nullptr;
    UINT dpi = 0;
    RECT window{};
    HMONITOR best = nullptr;
    long long bestScore = 0;
};

static BOOL CALLBACK MonitorForDpiProc(HMONITOR hmonitor, HDC, LPRECT rc, LPARAM lp) {
    auto search = (MonitorForDpiSearch*)lp;
    UINT dpiX = 0;
    UINT dpiY = 0;
    if (FAILED(search->getDpiForMonitor(hmonitor, 0 /* MDT_EFFECTIVE_DPI */, &dpiX, &dpiY)) || dpiX != search->dpi) {
        return TRUE;
    }
    // prefer the monitor the window overlaps most, then the nearest one
    RECT overlap{};
    long long score;
    if (IntersectRect(&overlap, rc, &search->window)) {
        score = (long long)(overlap.right - overlap.left) * (overlap.bottom - overlap.top);
    } else {
        long long dx = ((rc->left + rc->right) - (search->window.left + search->window.right)) / 2;
        long long dy = ((rc->top + rc->bottom) - (search->window.top + search->window.bottom)) / 2;
        score = -(dx * dx + dy * dy);
    }
    if (!search->best || score > search->bestScore) {
        search->best = hmonitor;
        search->bestScore = score;
    }
    return TRUE;
}

// The monitor a window moving to `dpi` is moving to: one with that DPI, the one it overlaps most or the nearest.
static HMONITOR MonitorForDpi(HWND hwnd, int dpi) {
    MonitorForDpiSearch search;
    static HMODULE shcore = LoadLibraryExW(L"shcore.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    static auto getDpiForMonitor =
        shcore ? (decltype(search.getDpiForMonitor))GetProcAddress(shcore, "GetDpiForMonitor") : nullptr;
    search.getDpiForMonitor = getDpiForMonitor;
    search.dpi = (UINT)dpi;
    GetWindowRect(hwnd, &search.window);
    if (search.getDpiForMonitor) {
        EnumDisplayMonitors(nullptr, nullptr, MonitorForDpiProc, (LPARAM)&search);
    }
    return search.best ? search.best : MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
}

ScopedDpiOverride::ScopedDpiOverride(HWND hwnd, int newDpi) {
    // The UI scale depends on the monitor the window is moving to.
    const int dpi = RoundUp(newDpi, 4);
    gDpiOverridePercent = GetUltraDpiScaleFor(MonitorForDpi(hwnd, newDpi), dpi);
    gDpiOverrideDpi = dpi;
    gDpiOverrideHwnd = hwnd;
}

ScopedDpiOverride::~ScopedDpiOverride() {
    gDpiOverrideHwnd = nullptr;
}

SIZE DpiWindowSizeForClient(HWND hwnd, int clientDx, int clientDy, int dpi) {
    RECT r{0, 0, clientDx, clientDy};
    const DWORD style = (DWORD)GetWindowLongW(hwnd, GWL_STYLE);
    const DWORD exStyle = (DWORD)GetWindowLongW(hwnd, GWL_EXSTYLE);
    using AdjustForDpiFn = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT);
    static auto adjustForDpi =
        (AdjustForDpiFn)GetProcAddress(GetModuleHandleW(L"user32.dll"), "AdjustWindowRectExForDpi");
    if (!adjustForDpi || !adjustForDpi(&r, style, FALSE, exStyle, (UINT)dpi)) {
        // scale the current frame instead
        RECT window{};
        RECT client{};
        GetWindowRect(hwnd, &window);
        GetClientRect(hwnd, &client);
        const int oldDpi = DpiGetForHwnd(hwnd);
        r.right += MulDiv((window.right - window.left) - client.right, dpi, oldDpi);
        r.bottom += MulDiv((window.bottom - window.top) - client.bottom, dpi, oldDpi);
    }
    return SIZE{r.right - r.left, r.bottom - r.top};
}

int ScaleUltraPixels(int pixels, HWND hwnd) {
    return MulDiv(pixels, GetUltraDpiScale(hwnd), 100);
}

int DpiScale(HWND hwnd, int x) {
    return MulDiv(x, DpiGet(hwnd) * GetUltraDpiScale(hwnd), 9600);
}

void DpiScale(HWND hwnd, int& x1, int& x2) {
    const int scale = DpiGet(hwnd) * GetUltraDpiScale(hwnd);
    x1 = MulDiv(x1, scale, 9600);
    x2 = MulDiv(x2, scale, 9600);
}

int DpiScale(HDC hdc, int x) {
    const HWND hwnd = WindowFromDC(hdc);
    const int dpi = hwnd ? DpiGet(hwnd) : GetDeviceCaps(hdc, LOGPIXELSX);
    return MulDiv(x, dpi * GetUltraDpiScale(hwnd), 9600);
}
