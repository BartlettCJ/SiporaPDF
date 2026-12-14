/* SiporaPDF start page controls and tile drawing. License: GPLv3. */

#include "utils/BaseUtil.h"
#include "utils/ScopedWin.h"
#include "utils/Dpi.h"
#include "utils/DirIter.h"
#include "utils/FileUtil.h"
#include "utils/WinUtil.h"

#include <commoncontrols.h>

#include "wingui/UIModels.h"

#include "Settings.h"
#include "GlobalPrefs.h"
#include "FileHistory.h"
#include "FileThumbnails.h"
#include "AppSettings.h"
#include "MainWindow.h"
#include "SumatraConfig.h"
#include "Theme.h"
#include "Translations.h"
#include "SiporaDocCopies.h"
#include "SiporaHomeOrder.h"
#include "SiporaHomeThumbnails.h"
#include "SiporaLastView.h"

// the corner diameter of tiles at 100%
constexpr int kTileCornerDiameter = 10;

static COLORREF BlendColor(COLORREF from, COLORREF to, int percent) {
    int r = GetRValue(from) + (GetRValue(to) - GetRValue(from)) * percent / 100;
    int g = GetGValue(from) + (GetGValue(to) - GetGValue(from)) * percent / 100;
    int b = GetBValue(from) + (GetBValue(to) - GetBValue(from)) * percent / 100;
    return RGB(r, g, b);
}

// the fill of file type tiles and of the buttons
static COLORREF TileColor() {
    return BlendColor(ThemeMainWindowBackgroundColor(), ThemeWindowTextColor(), 7);
}

int TileCornerDiameter(HDC hdc) {
    return DpiScale(hdc, kTileCornerDiameter);
}

// --- the controls

// a tick box with its label, and a button
struct ControlPairMetrics {
    Size boxText;
    int boxSize = 0;
    int boxGap = 0;
    int buttonDx = 0;
    int buttonDy = 0;
    int total = 0;
};

static ControlPairMetrics GetPairMetrics(HDC hdc, HFONT font, const char* boxText, const char* buttonText) {
    ControlPairMetrics m;
    m.boxText = HdcMeasureText(hdc, boxText, font);
    Size button = HdcMeasureText(hdc, buttonText, font);
    m.boxSize = DpiScale(hdc, 13);
    m.boxGap = DpiScale(hdc, 6);
    m.buttonDx = button.dx + 2 * DpiScale(hdc, 10);
    m.buttonDy = button.dy + 2 * DpiScale(hdc, 3);
    m.total = m.boxSize + m.boxGap + m.boxText.dx + DpiScale(hdc, 12) + m.buttonDx;
    return m;
}

static ControlPairMetrics HistoryMetrics(HDC hdc, HFONT font) {
    return GetPairMetrics(hdc, font, _TRA("Save history"), _TRA("Clear history"));
}

static ControlPairMetrics ThumbnailMetrics(HDC hdc, HFONT font) {
    return GetPairMetrics(hdc, font, _TRA("Save thumbnails"), _TRA("Clear thumbnails"));
}

static int PairGap(HDC hdc) {
    return DpiScale(hdc, 28);
}

static int ControlLineDy(const ControlPairMetrics& h, const ControlPairMetrics& t) {
    return std::max(std::max(h.buttonDy, h.boxText.dy), std::max(t.buttonDy, t.boxText.dy));
}

static int StackGap(HDC hdc) {
    return DpiScale(hdc, 8);
}

Size MeasureThumbnailControls(HDC hdc, HFONT font, bool stacked) {
    ControlPairMetrics h = HistoryMetrics(hdc, font);
    ControlPairMetrics t = ThumbnailMetrics(hdc, font);
    int dy = ControlLineDy(h, t);
    if (stacked) {
        return {std::max(h.total, t.total), 2 * dy + StackGap(hdc)};
    }
    return {h.total + PairGap(hdc) + t.total, dy};
}

// lays out one pair from `left`, centred on the line at cy: tick box, label, button
// (mirrored for right-to-left)
static void LayoutPair(const ControlPairMetrics& m, int left, int cy, bool isRtl, Rect& box, Rect& label,
                       Rect& button) {
    if (!isRtl) {
        box = Rect(left, cy - m.boxSize / 2, m.boxSize, m.boxSize);
        label = Rect(left + m.boxSize + m.boxGap, cy - m.boxText.dy / 2, m.boxText.dx, m.boxText.dy);
        button = Rect(left + m.total - m.buttonDx, cy - m.buttonDy / 2, m.buttonDx, m.buttonDy);
    } else {
        button = Rect(left, cy - m.buttonDy / 2, m.buttonDx, m.buttonDy);
        box = Rect(left + m.total - m.boxSize, cy - m.boxSize / 2, m.boxSize, m.boxSize);
        label = Rect(box.x - m.boxGap - m.boxText.dx, cy - m.boxText.dy / 2, m.boxText.dx, m.boxText.dy);
    }
}

ThumbnailControls LayoutThumbnailControls(MainWindow* win, HDC hdc, HFONT font, int left, int y, int dy, bool isRtl,
                                          bool stacked) {
    ThumbnailControls c;
    ControlPairMetrics h = HistoryMetrics(hdc, font);
    ControlPairMetrics t = ThumbnailMetrics(hdc, font);
    if (stacked) {
        // the history pair above the thumbnails pair, both from the leading edge
        int lineDy = ControlLineDy(h, t);
        int dx = std::max(h.total, t.total);
        int histLeft = isRtl ? left + dx - h.total : left;
        int thumbLeft = isRtl ? left + dx - t.total : left;
        LayoutPair(h, histLeft, y + lineDy / 2, isRtl, c.historyBox, c.historyBoxLabel, c.historyButton);
        LayoutPair(t, thumbLeft, y + lineDy + StackGap(hdc) + lineDy / 2, isRtl, c.box, c.boxLabel, c.button);
    } else {
        int cy = y + dy / 2;
        // in reading order: the history pair, then the thumbnails pair
        int histLeft = isRtl ? left + t.total + PairGap(hdc) : left;
        int thumbLeft = isRtl ? left : left + h.total + PairGap(hdc);
        LayoutPair(h, histLeft, cy, isRtl, c.historyBox, c.historyBoxLabel, c.historyButton);
        LayoutPair(t, thumbLeft, cy, isRtl, c.box, c.boxLabel, c.button);
    }

    int pad = DpiScale(hdc, 4);
    Rect histArea = c.historyBox.Union(c.historyBoxLabel);
    histArea.Inflate(pad, pad);
    win->staticLinks.Append(new StaticLink(histArea, kLinkSaveHistory));
    win->staticLinks.Append(new StaticLink(c.historyButton, kLinkClearHistory));
    Rect boxArea = c.box.Union(c.boxLabel);
    boxArea.Inflate(pad, pad);
    win->staticLinks.Append(new StaticLink(boxArea, kLinkSaveThumbnails));
    win->staticLinks.Append(new StaticLink(c.button, kLinkClearThumbnails));
    return c;
}

static void DrawTickBox(HDC hdc, const Rect& b, bool ticked, COLORREF textColor) {
    {
        AutoDeletePen pen(CreatePen(PS_SOLID, std::max(1, DpiScale(hdc, 1)), textColor));
        ScopedSelectPen selPen(hdc, pen);
        ScopedSelectObject selBrush(hdc, GetStockBrush(NULL_BRUSH));
        Rectangle(hdc, b.x, b.y, b.x + b.dx, b.y + b.dy);
    }
    if (ticked) {
        AutoDeletePen pen(CreatePen(PS_SOLID, std::max(2, DpiScale(hdc, 2)), textColor));
        ScopedSelectPen selPen(hdc, pen);
        POINT tick[3] = {{b.x + b.dx * 22 / 100, b.y + b.dy * 52 / 100},
                         {b.x + b.dx * 42 / 100, b.y + b.dy * 72 / 100},
                         {b.x + b.dx * 78 / 100, b.y + b.dy * 30 / 100}};
        Polyline(hdc, tick, 3);
    }
}

// a filled rounded rectangle with an outline, and its text
static void DrawButton(HDC hdc, const Rect& r, const char* text, HFONT font, COLORREF textColor) {
    {
        COLORREF border = BlendColor(ThemeMainWindowBackgroundColor(), textColor, 45);
        AutoDeletePen pen(CreatePen(PS_SOLID, std::max(1, DpiScale(hdc, 1)), border));
        AutoDeleteBrush brush(CreateSolidBrush(TileColor()));
        ScopedSelectPen selPen(hdc, pen);
        ScopedSelectObject selBrush(hdc, brush);
        int radius = DpiScale(hdc, 6);
        RoundRect(hdc, r.x, r.y, r.x + r.dx, r.y + r.dy, radius, radius);
    }
    uint fmt = DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX;
    HdcDrawText(hdc, text, r, fmt, font);
}

void DrawThumbnailControls(HDC hdc, const ThumbnailControls& c, HFONT font, bool isRtl) {
    COLORREF textColor = ThemeWindowTextColor();
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, textColor);
    uint fmt = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | (isRtl ? DT_RIGHT : DT_LEFT);

    DrawTickBox(hdc, c.historyBox, gGlobalPrefs->rememberOpenedFiles, textColor);
    HdcDrawText(hdc, _TRA("Save history"), c.historyBoxLabel, fmt, font);
    DrawButton(hdc, c.historyButton, _TRA("Clear history"), font, textColor);

    DrawTickBox(hdc, c.box, gGlobalPrefs->saveThumbnails, textColor);
    HdcDrawText(hdc, _TRA("Save thumbnails"), c.boxLabel, fmt, font);
    DrawButton(hdc, c.button, _TRA("Clear thumbnails"), font, textColor);
}

// --- tiles

void DrawFileTypeTile(HDC hdc, const Rect& tile, int iconIdx) {
    {
        COLORREF fill = TileColor();
        AutoDeletePen pen(CreatePen(PS_SOLID, 1, fill));
        AutoDeleteBrush brush(CreateSolidBrush(fill));
        ScopedSelectPen selPen(hdc, pen);
        ScopedSelectObject selBrush(hdc, brush);
        int corner = TileCornerDiameter(hdc);
        RoundRect(hdc, tile.x, tile.y, tile.x + tile.dx, tile.y + tile.dy, corner, corner);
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

static void AddRoundRect(Gdiplus::GraphicsPath& path, float x, float y, float dx, float dy, float d) {
    d = std::min(d, std::min(dx, dy));
    if (d <= 0) {
        path.AddRectangle(Gdiplus::RectF(x, y, dx, dy));
        return;
    }
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + dx - d, y, d, d, 270, 90);
    path.AddArc(x + dx - d, y + dy - d, d, d, 0, 90);
    path.AddArc(x, y + dy - d, d, d, 90, 90);
    path.CloseFigure();
}

static Gdiplus::Color GdipColor(COLORREF c, int alpha) {
    return Gdiplus::Color((BYTE)alpha, GetRValue(c), GetGValue(c), GetBValue(c));
}

// a dark shadow on light backgrounds, a light one on dark backgrounds (where a dark
// one would not show)
static bool IsDarkBackground() {
    COLORREF bg = ThemeMainWindowBackgroundColor();
    int lum = (GetRValue(bg) * 299 + GetGValue(bg) * 587 + GetBValue(bg) * 114) / 1000;
    return lum < 128;
}

// the shadow builds up from layers, darkest under the tile at x, y
static void FillShadowLayers(Gdiplus::Graphics& g, int x, int y, int dx, int dy, int off, int blur, int corner,
                             COLORREF col, int alpha) {
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::SolidBrush brush(GdipColor(col, alpha));
    for (int i = blur; i >= 0; i--) {
        Gdiplus::GraphicsPath path;
        float lx = (float)(x + off - i);
        float ly = (float)(y + off - i);
        AddRoundRect(path, lx, ly, (float)(dx + 2 * i), (float)(dy + 2 * i), (float)(corner + 2 * i));
        g.FillPath(&brush, &path);
    }
}

// Antialiased layers are slow to fill for every tile at every paint, so each look of
// the shadow is rendered once, around a small page, and tiles take it in nine pieces
// (see HomeShadowSprite).
struct ShadowSprite {
    int off = 0;
    int blur = 0;
    int corner = 0;
    COLORREF col = 0;
    int alpha = 0;
    HomeShadowSprite geo;
    // premultiplied 32-bit pixels
    HBITMAP bmp = nullptr;
};

// a few looks: resting and lifted tiles, for the themes and scales in use
static Vec<ShadowSprite*> gShadowSprites;
constexpr int kMaxShadowSprites = 8;

static ShadowSprite* GetShadowSprite(int off, int blur, int corner, COLORREF col, int alpha) {
    for (ShadowSprite* s : gShadowSprites) {
        if (s->off == off && s->blur == blur && s->corner == corner && s->col == col && s->alpha == alpha) {
            return s;
        }
    }
    HomeShadowSprite geo = HomeShadowSpriteGeometry(off, blur, corner);
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader);
    bmi.bmiHeader.biWidth = geo.size;
    bmi.bmiHeader.biHeight = -geo.size;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(nullptr, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp || !bits) {
        if (bmp) {
            DeleteObject(bmp);
        }
        return nullptr;
    }
    ZeroMemory(bits, (size_t)geo.size * geo.size * 4);
    {
        Gdiplus::Bitmap pixels(geo.size, geo.size, geo.size * 4, PixelFormat32bppPARGB, (BYTE*)bits);
        Gdiplus::Graphics g(&pixels);
        FillShadowLayers(g, geo.origin, geo.origin, geo.page, geo.page, off, blur, corner, col, alpha);
    }
    GdiFlush();
    if (gShadowSprites.Size() >= kMaxShadowSprites) {
        ShadowSprite* oldest = gShadowSprites.at(0);
        gShadowSprites.RemoveAt(0);
        DeleteObject(oldest->bmp);
        delete oldest;
    }
    auto s = new ShadowSprite();
    s->off = off;
    s->blur = blur;
    s->corner = corner;
    s->col = col;
    s->alpha = alpha;
    s->geo = geo;
    s->bmp = bmp;
    gShadowSprites.Append(s);
    return s;
}

static bool DrawShadowFromSprite(HDC hdc, const Rect& tile, ShadowSprite* s) {
    Rect src[9], dst[9];
    if (!s || !HomeShadowSlices(s->geo, HomeShadowBounds(s->geo, tile), src, dst)) {
        return false;
    }
    HDC dc = CreateCompatibleDC(hdc);
    if (!dc) {
        return false;
    }
    HGDIOBJ prev = SelectObject(dc, s->bmp);
    BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    for (int i = 0; i < 9; i++) {
        const Rect& d = dst[i];
        const Rect& r = src[i];
        if (!d.IsEmpty()) {
            GdiAlphaBlend(hdc, d.x, d.y, d.dx, d.dy, dc, r.x, r.y, r.dx, r.dy, bf);
        }
    }
    SelectObject(dc, prev);
    DeleteDC(dc);
    return true;
}

void DrawTileShadow(HDC hdc, const Rect& tile, bool lifted) {
    bool dark = IsDarkBackground();
    COLORREF col = dark ? ThemeWindowTextColor() : RGB(0, 0, 0);
    int off = DpiScale(hdc, lifted ? 6 : 3);
    int blur = std::max(2, DpiScale(hdc, lifted ? 9 : 6));
    int alpha = std::max(1, (dark ? 70 : 90) / blur);
    int corner = TileCornerDiameter(hdc);
    if (DrawShadowFromSprite(hdc, tile, GetShadowSprite(off, blur, corner, col, alpha))) {
        return;
    }
    // without a sprite, or for a tile too small for the pieces
    Gdiplus::Graphics g(hdc);
    FillShadowLayers(g, tile.x, tile.y, tile.dx, tile.dy, off, blur, corner, col, alpha);
}

void DrawTilePinMark(HDC hdc, const Rect& tile, bool isRtl) {
    COLORREF bg = ThemeMainWindowBackgroundColor();
    COLORREF fg = ThemeWindowTextColor();
    float d = (float)DpiScale(hdc, 22);
    float margin = (float)DpiScale(hdc, 5);
    float x = isRtl ? tile.x + margin : tile.x + tile.dx - margin - d;
    float y = tile.y + margin;
    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::SolidBrush disc(GdipColor(bg, 255));
    Gdiplus::Pen outline(GdipColor(fg, 255), std::max(1.f, (float)DpiScale(hdc, 1)));
    g.FillEllipse(&disc, x, y, d, d);
    g.DrawEllipse(&outline, x, y, d, d);

    // a pushpin, head to the top right, drawn pointing down and turned 45 degrees
    float s = d / 2;
    g.TranslateTransform(x + s, y + s);
    g.RotateTransform(45);
    Gdiplus::SolidBrush ink(GdipColor(fg, 255));
    g.FillRectangle(&ink, -0.32f * s, -0.72f * s, 0.64f * s, 0.18f * s);
    g.FillRectangle(&ink, -0.17f * s, -0.56f * s, 0.34f * s, 0.46f * s);
    g.FillRectangle(&ink, -0.42f * s, -0.14f * s, 0.84f * s, 0.16f * s);
    Gdiplus::Pen needle(GdipColor(fg, 255), std::max(1.f, 0.13f * s));
    g.DrawLine(&needle, 0.f, 0.f, 0.f, 0.74f * s);
}

void DrawTilePlaceholder(HDC hdc, const Rect& tile) {
    COLORREF fg = ThemeWindowTextColor();
    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    float w = std::max(1.f, (float)DpiScale(hdc, 2));
    Gdiplus::Pen pen(GdipColor(fg, 160), w);
    pen.SetDashStyle(Gdiplus::DashStyleDash);
    Gdiplus::GraphicsPath path;
    float inset = w / 2;
    AddRoundRect(path, tile.x + inset, tile.y + inset, tile.dx - 2 * inset, tile.dy - 2 * inset,
                 (float)TileCornerDiameter(hdc));
    g.DrawPath(&pen, &path);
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
    int corner = TileCornerDiameter(hdc);
    HRGN clip = CreateRoundRectRgn(rc.x, rc.y, rc.x + rc.dx, rc.y + rc.dy, corner, corner);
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

// --- the taskbar's Recent list

enum class ShellRecentOp {
    Add,
    Remove,
    RemoveAll,
};

// Every change SiporaPDF makes to the taskbar's Recent list goes through here.
static void UpdateShellRecentDocs(ShellRecentOp op, const char* path) {
    if (op == ShellRecentOp::Add) {
        AddPathToRecentDocs(path);
        return;
    }
    IApplicationDestinations* dest = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ApplicationDestinations, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dest));
    if (FAILED(hr) || !dest) {
        return;
    }
    dest->SetAppID(kAppUserModelId);
    if (op == ShellRecentOp::RemoveAll) {
        dest->RemoveAllDestinations();
    } else {
        IShellItem* item = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(ToWStrTemp(path), nullptr, IID_PPV_ARGS(&item))) && item) {
            dest->RemoveDestination(item);
            item->Release();
        }
    }
    dest->Release();
}

void AddToShellRecentDocs(const char* path) {
    if (!gGlobalPrefs->rememberOpenedFiles) {
        return;
    }
    UpdateShellRecentDocs(ShellRecentOp::Add, path);
}

// --- clearing

enum class ClearChoice {
    Cancel,
    All,
    OnlyUnpinned,
};

constexpr int kBtnIdAll = 101;
constexpr int kBtnIdOnlyUnpinned = 102;
constexpr int kBtnIdClear = 103;

// A question with buttons at the bottom right, Cancel last; Esc cancels.
// `threeWay`: [Yes, all] [Only unpinned] [Cancel], with Only unpinned the default;
// else [`clearText`] [Cancel].
static ClearChoice AskClear(HWND hwnd, const char* question, bool threeWay, const char* clearText) {
    TASKDIALOG_BUTTON buttons[3];
    int n = 0;
    if (threeWay) {
        buttons[n].nButtonID = kBtnIdAll;
        buttons[n++].pszButtonText = ToWStrTemp(_TRA("Yes, all"));
        buttons[n].nButtonID = kBtnIdOnlyUnpinned;
        buttons[n++].pszButtonText = ToWStrTemp(_TRA("Only unpinned"));
    } else {
        buttons[n].nButtonID = kBtnIdClear;
        buttons[n++].pszButtonText = ToWStrTemp(clearText);
    }
    buttons[n].nButtonID = IDCANCEL;
    buttons[n++].pszButtonText = ToWStrTemp(_TRA("Cancel"));

    DWORD flags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
    if (trans::IsCurrLangRtl()) {
        flags |= TDF_RTL_LAYOUT;
    }
    TASKDIALOGCONFIG cfg{};
    cfg.cbSize = sizeof(cfg);
    cfg.hwndParent = hwnd;
    cfg.dwFlags = flags;
    cfg.pszWindowTitle = ToWStrTemp(kAppName);
    cfg.pszMainInstruction = ToWStrTemp(question);
    cfg.cButtons = n;
    cfg.pButtons = buttons;
    cfg.nDefaultButton = threeWay ? kBtnIdOnlyUnpinned : kBtnIdClear;
    int pressed = IDCANCEL;
    if (FAILED(TaskDialogIndirect(&cfg, &pressed, nullptr, nullptr))) {
        return ClearChoice::Cancel;
    }
    switch (pressed) {
        case kBtnIdAll:
        case kBtnIdClear:
            return ClearChoice::All;
        case kBtnIdOnlyUnpinned:
            return ClearChoice::OnlyUnpinned;
    }
    return ClearChoice::Cancel;
}

static Vec<FileState*>* HistoryStates() {
    return gFileHistory.states;
}

static bool HasPinnedDocument() {
    Vec<FileState*>* states = HistoryStates();
    if (!states) {
        return false;
    }
    for (FileState* fs : *states) {
        if (fs->isPinned) {
            return true;
        }
    }
    return false;
}

// the copies of a document whose tiles are pinned
static void PinnedCopyIds(FileState* fs, Vec<int>& ids) {
    int n = DocCopyCount(fs);
    for (int i = 0; i < n; i++) {
        int id = DocCopyIdAt(fs, i);
        if (IsDocCopyPinned(fs, id)) {
            ids.Append(id);
        }
    }
}

// the thumbnails and last-view pictures that belong to pinned tiles
static void PinnedPictures(StrVec& paths) {
    Vec<FileState*>* states = HistoryStates();
    if (!states) {
        return;
    }
    for (FileState* fs : *states) {
        if (!fs->isPinned) {
            continue;
        }
        TempStr thumb = GetThumbnailPathTemp(fs->filePath);
        if (thumb) {
            paths.Append(thumb);
        }
        Vec<int> ids;
        PinnedCopyIds(fs, ids);
        for (int id : ids) {
            TempStr pic = GetLastViewPicturePathTemp(fs->filePath, id);
            if (pic) {
                paths.Append(pic);
            }
        }
    }
}

static bool PinnedDocumentsHavePictures() {
    StrVec paths;
    PinnedPictures(paths);
    for (char* p : paths) {
        if (file::Exists(p)) {
            return true;
        }
    }
    return false;
}

// deletes every picture in the thumbnail folder except those of pinned tiles
static void ClearUnpinnedThumbnails() {
    StrVec keep;
    PinnedPictures(keep);
    TempStr dir = GetThumbnailCacheDirTemp();
    StrVec toDelete;
    if (dir && dir::Exists(dir)) {
        DirIter di{dir};
        for (DirIterEntry* de : di) {
            bool kept = false;
            for (char* k : keep) {
                if (str::EqI(k, de->filePath)) {
                    kept = true;
                    break;
                }
            }
            if (!kept) {
                toDelete.Append(de->filePath);
            }
        }
    }
    for (char* p : toDelete) {
        file::Delete(p);
    }
    ForgetLastViewPictures();
    Vec<FileState*>* states = HistoryStates();
    if (states) {
        for (FileState* fs : *states) {
            if (!fs->isPinned) {
                delete fs->thumbnail;
                fs->thumbnail = nullptr;
            }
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
    Vec<FileState*>* states = HistoryStates();
    if (states) {
        for (FileState* fs : *states) {
            delete fs->thumbnail;
            fs->thumbnail = nullptr;
        }
    }
    RedrawHomePages();
}

void OnClearThumbnails(MainWindow* win) {
    if (!PinnedDocumentsHavePictures()) {
        ClearThumbnails();
        return;
    }
    ClearChoice choice = AskClear(win->hwndFrame, _TRA("Also clear thumbnails of pinned documents?"), true, nullptr);
    if (choice == ClearChoice::All) {
        ClearThumbnails();
    } else if (choice == ClearChoice::OnlyUnpinned) {
        ClearUnpinnedThumbnails();
        RedrawHomePages();
    }
}

// Forgets a document's places, settings and pictures. A document with favorites
// keeps a hidden entry holding only them, as Remove From History does.
static bool ForgetDocument(Vec<FileState*>* states, int idx) {
    FileState* fs = states->at(idx);
    TempStr path = str::DupTemp(fs->filePath);
    DeleteThumbnailForFile(path);
    DeleteLastViewPictures(path);
    ForgetRecentlyClosedDocument(path);
    if (fs->favorites->size() == 0) {
        states->RemoveAt(idx);
        DeleteFileState(fs);
        return true;
    }
    FileState* fresh = NewFileState(path);
    std::swap(fresh->favorites, fs->favorites);
    std::swap(*fresh, *fs);
    fs->isMissing = true;
    fs->useDefaultState = true;
    DeleteFileState(fresh);
    return false;
}

static void ClearHistoryNow(bool onlyUnpinned) {
    Vec<FileState*>* states = HistoryStates();
    StrVec removed;
    if (states) {
        for (int i = states->Size() - 1; i >= 0; i--) {
            FileState* fs = states->at(i);
            if (onlyUnpinned && fs->isPinned) {
                // a document with a pinned tile stays; its unpinned copies go
                int n = DocCopyCount(fs);
                Vec<int> drop;
                for (int k = 0; k < n; k++) {
                    int id = DocCopyIdAt(fs, k);
                    if (!IsDocCopyPinned(fs, id)) {
                        drop.Append(id);
                    }
                }
                for (int id : drop) {
                    RemoveDocCopy(fs, id);
                }
                continue;
            }
            removed.Append(fs->filePath);
            ForgetDocument(states, i);
        }
    }
    if (onlyUnpinned) {
        for (char* path : removed) {
            UpdateShellRecentDocs(ShellRecentOp::Remove, path);
        }
    } else {
        UpdateShellRecentDocs(ShellRecentOp::RemoveAll, nullptr);
        // also pictures left by documents no longer in the history
        DeleteThumbnailCacheDirectory();
        ForgetLastViewPictures();
    }
}

static bool HasHistory() {
    Vec<FileState*>* states = HistoryStates();
    return states && states->Size() > 0;
}

// the Clear history question; Cancel if the user cancels
static ClearChoice AskClearHistory(MainWindow* win) {
    if (HasPinnedDocument()) {
        return AskClear(win->hwndFrame, _TRA("Also clear pinned documents?"), true, nullptr);
    }
    return AskClear(win->hwndFrame, _TRA("Clear history?"), false, _TRA("Clear history"));
}

void OnClearHistory(MainWindow* win) {
    if (!HasHistory()) {
        UpdateShellRecentDocs(ShellRecentOp::RemoveAll, nullptr);
        return;
    }
    ClearChoice choice = AskClearHistory(win);
    if (choice == ClearChoice::Cancel) {
        return;
    }
    ClearHistoryNow(choice == ClearChoice::OnlyUnpinned);
    SaveSettings();
    RedrawHomePages();
}

void OnToggleSaveHistory(MainWindow* win) {
    if (!gGlobalPrefs->rememberOpenedFiles) {
        gGlobalPrefs->rememberOpenedFiles = true;
        SaveSettings();
        RedrawHomePages();
        return;
    }
    if (HasHistory()) {
        ClearChoice choice = AskClearHistory(win);
        if (choice == ClearChoice::Cancel) {
            return;
        }
        ClearHistoryNow(choice == ClearChoice::OnlyUnpinned);
    }
    gGlobalPrefs->rememberOpenedFiles = false;
    SaveSettings();
    RedrawHomePages();
}
