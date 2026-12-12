/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

int DpiGetForHwnd(HWND);
int DpiGet(HWND);
// The custom factor affects chrome helpers only. DpiGet reports monitor DPI.
void SetUltraDpiScale(int percent);
int GetUltraDpiScale(HWND hwnd = nullptr);
int ScaleUltraPixels(int pixels, HWND hwnd = nullptr);
// For WM_GETDPISCALEDSIZE: while it exists, DpiGet(), GetUltraDpiScale() and DpiScale() report the scale `hwnd` will
// have at `newDpi`, so the window can lay out its content and say what size it needs there.
struct ScopedDpiOverride {
    ScopedDpiOverride(HWND hwnd, int newDpi);
    ~ScopedDpiOverride();
};
// The window size that gives `hwnd` a client area of clientDx x clientDy at `dpi`.
SIZE DpiWindowSizeForClient(HWND hwnd, int clientDx, int clientDy, int dpi);
int DpiScale(HWND, int);
void DpiScale(HWND, int&, int&);

int DpiScale(HDC, int x);
