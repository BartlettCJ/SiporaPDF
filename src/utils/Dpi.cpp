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

int DpiGet(HWND hwnd) {
    int dpi = DpiGetForHwnd(hwnd);
    dpi = RoundUp(dpi, 4);
    return dpi;
}

static int gUltraDpiScalePercent = 100;

void SetUltraDpiScale(int percent) {
    gUltraDpiScalePercent = percent == 0 ? 0 : std::clamp(percent, 75, 250);
}

int GetUltraDpiScale(HWND hwnd) {
    if (gUltraDpiScalePercent) {
        return gUltraDpiScalePercent;
    }
    if (!hwnd) {
        hwnd = GetActiveWindow();
    }
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    if (!GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &monitor)) {
        return 100;
    }
    const int width = monitor.rcMonitor.right - monitor.rcMonitor.left;
    const int height = monitor.rcMonitor.bottom - monitor.rcMonitor.top;
    if (std::max(width, height) < 3200 || std::min(width, height) < 1800) {
        return 100;
    }
    const int dpi = DpiGet(hwnd);
    if (dpi >= 216) {
        return 100;
    }
    return dpi >= 144 ? 125 : 150;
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
