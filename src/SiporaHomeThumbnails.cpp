/* SiporaPDF start page thumbnail controls. License: GPLv3. */

#include "utils/BaseUtil.h"
#include "utils/ScopedWin.h"
#include "utils/Dpi.h"
#include "utils/WinUtil.h"

#include <commoncontrols.h>

#include "wingui/UIModels.h"

#include "Settings.h"
#include "GlobalPrefs.h"
#include "FileHistory.h"
#include "FileThumbnails.h"
#include "AppSettings.h"
#include "MainWindow.h"
#include "Theme.h"
#include "Translations.h"
#include "SiporaHomeThumbnails.h"
#include "SiporaLastView.h"

// the corner radius of thumbnails on the start page
constexpr int kTileCornerRadius = 10;

static COLORREF BlendColor(COLORREF from, COLORREF to, int percent) {
    int r = GetRValue(from) + (GetRValue(to) - GetRValue(from)) * percent / 100;
    int g = GetGValue(from) + (GetGValue(to) - GetGValue(from)) * percent / 100;
    int b = GetBValue(from) + (GetBValue(to) - GetBValue(from)) * percent / 100;
    return RGB(r, g, b);
}

// the fill of file type tiles and of the Clear thumbnails button
static COLORREF TileColor() {
    return BlendColor(ThemeMainWindowBackgroundColor(), ThemeWindowTextColor(), 7);
}

struct ThumbnailControlsMetrics {
    Size boxText;
    int boxSize = 0;
    int boxGap = 0;
    int buttonDx = 0;
    int buttonDy = 0;
    int total = 0;
};

static ThumbnailControlsMetrics GetThumbnailControlsMetrics(HDC hdc, HFONT font) {
    ThumbnailControlsMetrics m;
    m.boxText = HdcMeasureText(hdc, _TRA("Save thumbnails"), font);
    Size buttonText = HdcMeasureText(hdc, _TRA("Clear thumbnails"), font);
    m.boxSize = DpiScale(hdc, 13);
    m.boxGap = DpiScale(hdc, 6);
    m.buttonDx = buttonText.dx + 2 * DpiScale(hdc, 10);
    m.buttonDy = buttonText.dy + 2 * DpiScale(hdc, 3);
    m.total = m.boxSize + m.boxGap + m.boxText.dx + DpiScale(hdc, 24) + m.buttonDx;
    return m;
}

Size MeasureThumbnailControls(HDC hdc, HFONT font) {
    ThumbnailControlsMetrics m = GetThumbnailControlsMetrics(hdc, font);
    return {m.total, std::max(m.buttonDy, m.boxText.dy)};
}

ThumbnailControls LayoutThumbnailControls(MainWindow* win, HDC hdc, HFONT font, int left, int y, int dy, bool isRtl) {
    ThumbnailControls c;
    ThumbnailControlsMetrics m = GetThumbnailControlsMetrics(hdc, font);
    Size boxText = m.boxText;
    int boxSize = m.boxSize;
    int boxGap = m.boxGap;
    int buttonDx = m.buttonDx;
    int buttonDy = m.buttonDy;
    int total = m.total;
    int cy = y + dy / 2;

    // in left-to-right order: tick box, its label, button; mirrored for right-to-left
    if (!isRtl) {
        c.box = Rect(left, cy - boxSize / 2, boxSize, boxSize);
        c.boxLabel = Rect(left + boxSize + boxGap, cy - boxText.dy / 2, boxText.dx, boxText.dy);
        c.button = Rect(left + total - buttonDx, cy - buttonDy / 2, buttonDx, buttonDy);
    } else {
        c.button = Rect(left, cy - buttonDy / 2, buttonDx, buttonDy);
        c.box = Rect(left + total - boxSize, cy - boxSize / 2, boxSize, boxSize);
        c.boxLabel = Rect(c.box.x - boxGap - boxText.dx, cy - boxText.dy / 2, boxText.dx, boxText.dy);
    }

    Rect boxArea = c.box.Union(c.boxLabel);
    boxArea.Inflate(DpiScale(hdc, 4), DpiScale(hdc, 4));
    win->staticLinks.Append(new StaticLink(boxArea, kLinkSaveThumbnails));
    win->staticLinks.Append(new StaticLink(c.button, kLinkClearThumbnails));
    return c;
}

void DrawThumbnailControls(HDC hdc, const ThumbnailControls& c, HFONT font, bool isRtl) {
    COLORREF textColor = ThemeWindowTextColor();
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, textColor);

    // tick box: a square outline, with a tick when thumbnails are saved
    {
        AutoDeletePen pen(CreatePen(PS_SOLID, std::max(1, DpiScale(hdc, 1)), textColor));
        ScopedSelectPen selPen(hdc, pen);
        ScopedSelectObject selBrush(hdc, GetStockBrush(NULL_BRUSH));
        const Rect& b = c.box;
        Rectangle(hdc, b.x, b.y, b.x + b.dx, b.y + b.dy);
    }
    if (gGlobalPrefs->saveThumbnails) {
        AutoDeletePen pen(CreatePen(PS_SOLID, std::max(2, DpiScale(hdc, 2)), textColor));
        ScopedSelectPen selPen(hdc, pen);
        const Rect& b = c.box;
        POINT tick[3] = {{b.x + b.dx * 22 / 100, b.y + b.dy * 52 / 100},
                         {b.x + b.dx * 42 / 100, b.y + b.dy * 72 / 100},
                         {b.x + b.dx * 78 / 100, b.y + b.dy * 30 / 100}};
        Polyline(hdc, tick, 3);
    }
    uint fmt = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | (isRtl ? DT_RIGHT : DT_LEFT);
    HdcDrawText(hdc, _TRA("Save thumbnails"), c.boxLabel, fmt, font);

    // button: a filled rounded rectangle with an outline
    {
        COLORREF border = BlendColor(ThemeMainWindowBackgroundColor(), textColor, 45);
        AutoDeletePen pen(CreatePen(PS_SOLID, std::max(1, DpiScale(hdc, 1)), border));
        AutoDeleteBrush brush(CreateSolidBrush(TileColor()));
        ScopedSelectPen selPen(hdc, pen);
        ScopedSelectObject selBrush(hdc, brush);
        const Rect& r = c.button;
        int radius = DpiScale(hdc, 6);
        RoundRect(hdc, r.x, r.y, r.x + r.dx, r.y + r.dy, radius, radius);
    }
    fmt = DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX;
    HdcDrawText(hdc, _TRA("Clear thumbnails"), c.button, fmt, font);
}

void DrawFileTypeTile(HDC hdc, const Rect& tile, int iconIdx) {
    {
        COLORREF fill = TileColor();
        AutoDeletePen pen(CreatePen(PS_SOLID, 1, fill));
        AutoDeleteBrush brush(CreateSolidBrush(fill));
        ScopedSelectPen selPen(hdc, pen);
        ScopedSelectObject selBrush(hdc, brush);
        RoundRect(hdc, tile.x, tile.y, tile.x + tile.dx, tile.y + tile.dy, kTileCornerRadius, kTileCornerRadius);
    }
    if (iconIdx < 0) {
        return;
    }
    // the system image lists share their indexes; take the larger list when the
    // icon is drawn larger than 48 pixels
    int size = DpiScale(hdc, 48);
    size = std::min(size, std::min(tile.dx, tile.dy) - DpiScale(hdc, 8));
    if (size <= 0) {
        return;
    }
    IImageList* list = nullptr;
    int listId = size <= 48 ? SHIL_EXTRALARGE : SHIL_JUMBO;
    if (FAILED(SHGetImageList(listId, __uuidof(IImageList), (void**)&list)) || !list) {
        return;
    }
    HICON icon = nullptr;
    if (SUCCEEDED(list->GetIcon(iconIdx, ILD_TRANSPARENT, &icon)) && icon) {
        int x = tile.x + (tile.dx - size) / 2;
        int y = tile.y + (tile.dy - size) / 2;
        DrawIconEx(hdc, x, y, icon, size, size, 0, nullptr, DI_NORMAL);
        DestroyIcon(icon);
    }
    list->Release();
}

Rect FitLastViewInTile(const Rect& tile, Size pic) {
    if (pic.IsEmpty()) {
        return tile;
    }
    float scale = std::min((float)tile.dx / (float)pic.dx, (float)tile.dy / (float)pic.dy);
    int dx = std::max(1, (int)(pic.dx * scale + 0.5f));
    int dy = std::max(1, (int)(pic.dy * scale + 0.5f));
    return Rect(tile.x + (tile.dx - dx) / 2, tile.y + tile.dy - dy, dx, dy);
}

void DrawLastViewTile(HDC hdc, const Rect& rc, RenderedBitmap* pic) {
    HDC dc = CreateCompatibleDC(hdc);
    if (!dc) {
        return;
    }
    Size sz = pic->GetSize();
    HRGN clip = CreateRoundRectRgn(rc.x, rc.y, rc.x + rc.dx, rc.y + rc.dy, kTileCornerRadius, kTileCornerRadius);
    SelectClipRgn(hdc, clip);
    HGDIOBJ prev = SelectObject(dc, pic->GetBitmap());
    int prevMode = SetStretchBltMode(hdc, HALFTONE);
    POINT prevOrg;
    SetBrushOrgEx(hdc, 0, 0, &prevOrg);
    StretchBlt(hdc, rc.x, rc.y, rc.dx, rc.dy, dc, 0, 0, sz.dx, sz.dy, SRCCOPY);
    SetBrushOrgEx(hdc, prevOrg.x, prevOrg.y, nullptr);
    SetStretchBltMode(hdc, prevMode);
    SelectObject(dc, prev);
    DeleteDC(dc);
    SelectClipRgn(hdc, nullptr);
    DeleteObject(clip);
}

static void RedrawHomePages() {
    for (MainWindow* win : gWindows) {
        if (win->IsCurrentTabAbout()) {
            win->RedrawAll(true);
        }
    }
}

void ToggleSaveThumbnails() {
    gGlobalPrefs->saveThumbnails = !gGlobalPrefs->saveThumbnails;
    SaveSettings();
    RedrawHomePages();
}

void ClearThumbnails() {
    // also deletes the last-view pictures, kept in the same folder
    DeleteThumbnailCacheDirectory();
    ForgetLastViewPictures();
    if (gFileHistory.states) {
        for (FileState* fs : *gFileHistory.states) {
            delete fs->thumbnail;
            fs->thumbnail = nullptr;
        }
    }
    RedrawHomePages();
}
