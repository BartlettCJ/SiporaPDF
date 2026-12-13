/* Copyright 2026 the SiporaPDF project authors.
   License: GPLv3 */

// Look of the installer and uninstaller window: the About artwork across the top of an ivory page, the version
// under it and the status message below. In high-contrast mode the artwork is replaced by the name in system
// colours. Header-only, so it needs no project file changes; used by InstallerCommon.cpp, Installer.cpp and
// Uninstaller.cpp.

#pragma once

#include "resource.h"
#include "SiporaVersion.h"

// From utils/Dpi.h and utils/GdiPlusUtil.h, which have no include guards.
int DpiScale(HWND, int);
Gdiplus::Bitmap* BitmapFromDataWin(const ByteSlice& bmpData);

namespace sipora {

inline bool InstallerHighContrast() {
    HIGHCONTRASTW hc{sizeof(HIGHCONTRASTW)};
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON);
}

// Window background: brand ivory, or the system window colour in high-contrast mode.
inline COLORREF InstallerBgColor() {
    return InstallerHighContrast() ? GetSysColor(COLOR_WINDOW) : RGB(0xF8, 0xF1, 0xE6);
}

// Text: brand ink, or the system text colour in high-contrast mode.
inline COLORREF InstallerTextColor() {
    return InstallerHighContrast() ? GetSysColor(COLOR_WINDOWTEXT) : RGB(0x30, 0x28, 0x24);
}

inline COLORREF InstallerErrorColor() {
    return InstallerHighContrast() ? GetSysColor(COLOR_WINDOWTEXT) : RGB(0xB3, 0x26, 0x1E);
}

// Draws the artwork scaled to the window width, 624 x 240 or, when drawn wider than 624 pixels, 1248 x 480.
inline bool InstallerDrawArtwork(Gdiplus::Graphics& g, Rect art) {
    LoadedDataResource res;
    const int id = art.dx > 624 ? IDR_SIPORA_ABOUT_HIDPI : IDR_SIPORA_ABOUT;
    if (!LockDataResource(id, &res)) {
        return false;
    }
    ByteSlice bytes((u8*)res.data, res.dataSize);
    Gdiplus::Bitmap* img = BitmapFromDataWin(bytes);
    if (!img) {
        return false;
    }
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    // Mirrored edge sampling keeps the scaled image's edges from fading into the background.
    Gdiplus::ImageAttributes attrs;
    attrs.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
    Gdiplus::Rect dst(art.x, art.y, art.dx, art.dy);
    auto status =
        g.DrawImage(img, dst, 0, 0, (int)img->GetWidth(), (int)img->GetHeight(), Gdiplus::UnitPixel, &attrs);
    delete img;
    return status == Gdiplus::Ok;
}

// bottomDy: height of the button row at the bottom of the window, 0 if unknown.
// skipMessage: the installation options are showing in the space the message would use.
inline void InstallerDrawFrame(Gdiplus::Graphics& g, HWND hwnd, Rect r, int bottomDy, bool skipMessage,
                               const char* msg, const char* msgError, bool rtl) {
    g.SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
    g.SetPageUnit(Gdiplus::UnitPixel);

    Gdiplus::Color bg, ink, err;
    bg.SetFromCOLORREF(InstallerBgColor());
    ink.SetFromCOLORREF(InstallerTextColor());
    err.SetFromCOLORREF(InstallerErrorColor());
    Gdiplus::SolidBrush bgBrush(bg);
    Gdiplus::SolidBrush inkBrush(ink);
    Gdiplus::SolidBrush errBrush(err);
    g.FillRectangle(&bgBrush, r.x - 1, r.y - 1, r.dx + 2, r.dy + 2);

    Gdiplus::StringFormat centered;
    centered.SetAlignment(Gdiplus::StringAlignmentCenter);
    centered.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    if (rtl) {
        centered.SetFormatFlags(Gdiplus::StringFormatFlagsDirectionRightToLeft);
    }

    Rect art(r.x, r.y, r.dx, MulDiv(r.dx, 240, 624));
    if (InstallerHighContrast() || !InstallerDrawArtwork(g, art)) {
        Gdiplus::Font title(L"Segoe UI Semibold", (float)DpiScale(hwnd, 40), Gdiplus::FontStyleRegular,
                            Gdiplus::UnitPixel);
        Gdiplus::RectF box((float)art.x, (float)art.y, (float)art.dx, (float)art.dy);
        g.DrawString(L"SiporaPDF", -1, &title, box, &centered, &inkBrush);
    }

    Gdiplus::Font versionFont(L"Segoe UI", (float)DpiScale(hwnd, 13), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    const float versionDy = (float)DpiScale(hwnd, 26);
    Gdiplus::RectF versionBox((float)r.x, (float)(art.y + art.dy), (float)r.dx, versionDy);
    g.DrawString(L"" SIPORA_RELEASE_VERSION, -1, &versionFont, versionBox, &centered, &inkBrush);

    if (skipMessage || (!msg && !msgError)) {
        return;
    }

    // The message, and any error under it, centred in the space between the version and the button row.
    const float margin = (float)DpiScale(hwnd, 16);
    const float textDx = (float)r.dx - 2 * margin;
    Gdiplus::Font msgFont(L"Segoe UI Semibold", (float)DpiScale(hwnd, 18), Gdiplus::FontStyleRegular,
                          Gdiplus::UnitPixel);
    Gdiplus::Font errFont(L"Segoe UI", (float)DpiScale(hwnd, 14), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::StringFormat wrapped;
    wrapped.SetAlignment(Gdiplus::StringAlignmentCenter);
    if (rtl) {
        wrapped.SetFormatFlags(Gdiplus::StringFormatFlagsDirectionRightToLeft);
    }
    TempWStr msgW = msg ? ToWStrTemp(msg) : nullptr;
    TempWStr errW = msgError ? ToWStrTemp(msgError) : nullptr;
    Gdiplus::RectF layout(0, 0, textDx, 10000.f);
    Gdiplus::RectF msgBox, errBox;
    if (msgW) {
        g.MeasureString(msgW, -1, &msgFont, layout, &wrapped, &msgBox);
    }
    if (errW) {
        g.MeasureString(errW, -1, &errFont, layout, &wrapped, &errBox);
    }
    const float gap = (msgW && errW) ? (float)DpiScale(hwnd, 6) : 0.f;
    const float totalDy = msgBox.Height + gap + errBox.Height;
    const float top = versionBox.GetBottom();
    const float bottom = (float)(r.y + r.dy - (bottomDy > 0 ? bottomDy : DpiScale(hwnd, 40)));
    float y = top + std::max(0.f, (bottom - top - totalDy) / 2.f);
    if (msgW) {
        Gdiplus::RectF box((float)r.x + margin, y, textDx, msgBox.Height);
        g.DrawString(msgW, -1, &msgFont, box, &wrapped, &inkBrush);
        y += msgBox.Height + gap;
    }
    if (errW) {
        Gdiplus::RectF box((float)r.x + margin, y, textDx, errBox.Height);
        g.DrawString(errW, -1, &errFont, box, &wrapped, &errBrush);
    }
}

} // namespace sipora
