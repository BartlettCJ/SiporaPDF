/* SiporaPDF sidebar width units. License: GPLv3. */
#pragma once

// SidebarDx is saved in pixels at 96 DPI and 100% UI scale. A window lays its
// sidebar out in its own pixels, at a layout scale of its monitor's DPI times
// its UI scale percent: 9600 at 96 DPI and 100%, 24000 at 192 DPI and 125%.
constexpr int kSidebarBaseLayoutScale = 96 * 100;

inline int SidebarLayoutScale(int dpi, int uiScalePercent) {
    return dpi * uiScalePercent;
}

// Width in pixels of a window at `layoutScale` for the saved width `savedDx`.
// `savedInBaseUnits` is false for a value written before the saved width had
// units (SidebarDxAt96Dpi absent or false): that value is in the pixels of the
// window that saved it and is used unchanged.
inline int SidebarDxToPixels(int savedDx, bool savedInBaseUnits, int layoutScale) {
    if (savedDx <= 0) {
        return 0;
    }
    if (!savedInBaseUnits || layoutScale <= 0) {
        return savedDx;
    }
    return MulDiv(savedDx, layoutScale, kSidebarBaseLayoutScale);
}

// Saved width for a sidebar `dx` pixels wide in a window at `layoutScale`.
inline int SidebarDxFromPixels(int dx, int layoutScale) {
    if (dx <= 0) {
        return 0;
    }
    if (layoutScale <= 0) {
        return dx;
    }
    return MulDiv(dx, kSidebarBaseLayoutScale, layoutScale);
}

// Width of a sidebar `dx` pixels wide after its window's layout scale changes
// from `oldLayoutScale` to `newLayoutScale` (a move to a monitor with another
// DPI or UI scale), so that it keeps its size relative to the interface.
inline int SidebarDxForScaleChange(int dx, int oldLayoutScale, int newLayoutScale) {
    if (dx <= 0 || oldLayoutScale <= 0 || newLayoutScale <= 0 || oldLayoutScale == newLayoutScale) {
        return dx;
    }
    return MulDiv(dx, newLayoutScale, oldLayoutScale);
}
