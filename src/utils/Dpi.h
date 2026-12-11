/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

int DpiGetForHwnd(HWND);
int DpiGet(HWND);
// The custom factor affects chrome helpers only. DpiGet reports monitor DPI.
void SetUltraDpiScale(int percent);
int GetUltraDpiScale(HWND hwnd = nullptr);
int ScaleUltraPixels(int pixels, HWND hwnd = nullptr);
int DpiScale(HWND, int);
void DpiScale(HWND, int&, int&);

int DpiScale(HDC, int x);
