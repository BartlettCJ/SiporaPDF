/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "utils/BaseUtil.h"
#include "utils/ScopedWin.h"
#include "utils/Dpi.h"
#include "utils/FileUtil.h"
#include "utils/GdiPlusUtil.h"
#include "utils/WinUtil.h"

#include "wingui/UIModels.h"
#include "wingui/Layout.h"
#include "wingui/WinGui.h"
#include "wingui/VirtWnd.h"

#include "Settings.h"
#include "DocController.h"
#include "EngineBase.h"
#include "SumatraConfig.h"
#include "FileHistory.h"
#include "AppColors.h"
#include "GlobalPrefs.h"
#include "Annotation.h"
#include "SumatraPDF.h"
#include "MainWindow.h"
#include "resource.h"
#include "Commands.h"
#include "FileThumbnails.h"
#include "HomePage.h"
#include "Translations.h"
#include "Version.h"
#include "Theme.h"
#include "AppSettings.h"
#include "AppTools.h"
#include "DarkModeSubclass.h"
#include "SiporaHomeThumbnails.h"
#include "SiporaLastView.h"
#include "utils/Log.h"

#ifndef ABOUT_USE_LESS_COLORS
#define ABOUT_LINE_OUTER_SIZE 2
#else
#define ABOUT_LINE_OUTER_SIZE 1
#endif
#define ABOUT_LINE_SEP_SIZE 1

constexpr COLORREF kAboutBorderCol = RGB(0, 0, 0);

constexpr int kAboutLeftRightSpaceDx = 8;
constexpr int kAboutMarginDx = 10;
constexpr int kAboutBoxMarginDy = 6;
constexpr int kAboutTxtDy = 6;
constexpr int kAboutRectPadding = 8;

constexpr int kInnerPadding = 8;

constexpr const char* kSumatraTxtFont = "Segoe UI Semibold";
constexpr int kSumatraTxtFontSize = 24;

constexpr const char* kVersionTxtFont = "Segoe UI Semibold";
constexpr int kVersionTxtFontSize = 12;

#define LAYOUT_LTR 0

static ATOM gAtomAbout;
static HWND gHwndAbout;
static Tooltip* gAboutTooltip = nullptr;
static const char* gClickedURL = nullptr;

struct AboutLayoutInfoEl {
    /* static data, must be provided */
    const char* leftTxt;
    const char* rightTxt;
    const char* url;

    /* data calculated by the layout */
    Rect leftPos;
    Rect rightPos;
};

// The build row uses the same 10-character revision form as the "based on" row.
static const char* GetShortCommitID() {
    static char buf[11];
    str::BufSet(buf, dimofi(buf), GetCommitID());
    return buf;
}

constexpr const char* kAboutManualPage = "index.html";
constexpr const char* kAboutSupportPage = "How-to-submit-bug-reports.html";

static AboutLayoutInfoEl gAboutLayoutInfo[] = {
    {"based on", SIPORA_UPSTREAM, SIPORA_UPSTREAM_URL},
    {"original authors", "Krzysztof J. Kowalczyk, Simon Bünzli and contributors", SIPORA_UPSTREAM_AUTHORS_URL},
    {"SiporaPDF by", "Chris Bartlett", nullptr},
    {"publisher", SIPORA_PUBLISHER, nullptr},
    {"manual", "SiporaPDF manual", kAboutManualPage},
    {"support", "Reporting a problem", kAboutSupportPage},
    {"project", "SiporaPDF repository", SIPORA_REPOSITORY_URL},
    {"issues", "SiporaPDF issue tracker", SIPORA_ISSUES_URL},
    {"downloads", "SiporaPDF releases", SIPORA_RELEASES_URL},
    {"MuPDF", GetMuPdfVersion(), nullptr},
    {"build", GetShortCommitID(), nullptr},
    {"licenses", "Open-source notices", SIPORA_NOTICES_FILE},
#if defined(PRE_RELEASE_VER)
    {"a note", "Pre-release version, for testing only!", nullptr},
#endif
#ifdef DEBUG
    {"a note", "Debug version, for testing only!", nullptr},
#endif
    {nullptr, nullptr, nullptr}};

static Vec<StaticLink*> gStaticLinks;

static TempStr GetAppVersionTemp() {
    char* s = str::DupTemp(SIPORA_RELEASE_VERSION);
    if (IsProcess64()) {
        s = str::JoinTemp(s, " 64-bit");
    }
    if (gIsDebugBuild) {
        s = str::JoinTemp(s, " (dbg)");
    }
    return s;
}

constexpr COLORREF kCol1 = RGB(196, 64, 50);
constexpr COLORREF kCol2 = RGB(227, 107, 35);
constexpr COLORREF kCol3 = RGB(93, 160, 40);
constexpr COLORREF kCol4 = RGB(69, 132, 190);
constexpr COLORREF kCol5 = RGB(112, 115, 207);

static void DrawSumatraVersion(HDC hdc, Rect rect) {
    uint fmt = DT_LEFT | DT_NOCLIP;
    HFONT fontSumatraTxt = CreateSimpleFont(hdc, kSumatraTxtFont, kSumatraTxtFontSize);
    HFONT fontVersionTxt = CreateSimpleFont(hdc, kVersionTxtFont, kVersionTxtFontSize);

    SetBkMode(hdc, TRANSPARENT);

    const char* txt = kAppName;
    Size txtSize = HdcMeasureText(hdc, txt, fmt, fontSumatraTxt);
    Rect mainRect(rect.x + (rect.dx - txtSize.dx) / 2, rect.y + (rect.dy - txtSize.dy) / 2, txtSize.dx, txtSize.dy);

    // draw SumatraPDF in colorful way
    Point pt = mainRect.TL();
    // colorful version
    static COLORREF cols[] = {kCol1, kCol2, kCol3, kCol4, kCol5, kCol5, kCol4, kCol3, kCol2, kCol1};
    char buf[2] = {};
    for (int i = 0; i < str::Leni(kAppName); i++) {
        SetTextColor(hdc, cols[i % dimofi(cols)]);
        buf[0] = kAppName[i];
        HdcDrawText(hdc, buf, pt, fmt, fontSumatraTxt);
        txtSize = HdcMeasureText(hdc, buf, fmt, fontSumatraTxt);
        pt.x += txtSize.dx;
    }

    SetTextColor(hdc, ThemeWindowTextColor());
    int x = mainRect.x + mainRect.dx + DpiScale(hdc, kInnerPadding);
    int y = mainRect.y;

    char* ver = GetAppVersionTemp();
    Point p = {x, y};
    HdcDrawText(hdc, ver, p, fmt, fontVersionTxt);
    p.y += DpiScale(hdc, 13);
    if (gIsPreReleaseBuild) {
        HdcDrawText(hdc, "Pre-release", p, fmt);
    }
}

// draw on the bottom right
static Rect DrawHideFrequentlyReadLink(HWND hwnd, HDC hdc, const char* txt) {
    HFONT fontLeftTxt = CreateSimpleFont(hdc, "Segoe UI", 16);

    VirtWndText w(hwnd, txt, fontLeftTxt);
    w.isRtl = IsUIRtl();
    w.withUnderline = true;
    Size txtSize = w.GetIdealSize(true);

    auto col = ThemeWindowLinkColor();
    ScopedSelectObject pen(hdc, CreatePen(PS_SOLID, 1, col), true);

    SetTextColor(hdc, col);
    SetBkMode(hdc, TRANSPARENT);
    Rect rc = ClientRect(hwnd);

    int innerPadding = DpiScale(hwnd, kInnerPadding);
    Rect r = {0, 0, txtSize.dx, txtSize.dy};
    PositionRB(rc, r);
    MoveXY(r, -innerPadding, -innerPadding);
    w.SetBounds(r);
    w.Paint(hdc);

    // make the click target larger
    r.Inflate(innerPadding, innerPadding);
    return r;
}

static Size CalcSumatraVersionSize(HDC hdc) {
    HFONT fontSumatraTxt = CreateSimpleFont(hdc, kSumatraTxtFont, kSumatraTxtFontSize);
    HFONT fontVersionTxt = CreateSimpleFont(hdc, kVersionTxtFont, kVersionTxtFontSize);

    /* calculate minimal top box size */
    Size sz = HdcMeasureText(hdc, kAppName, fontSumatraTxt);
    sz.dy = sz.dy + DpiScale(hdc, kAboutBoxMarginDy * 2);

    /* consider version and version-sub strings */
    TempStr ver = GetAppVersionTemp();
    Size txtSize = HdcMeasureText(hdc, ver, fontVersionTxt);
    int minWidth = txtSize.dx + DpiScale(hdc, 8);
    int dx = std::max(txtSize.dx, minWidth);
    sz.dx += 2 * (dx + DpiScale(hdc, kInnerPadding));
    return sz;
}

constexpr int kAboutCaptionDy = 24;

static Size CalcSiporaAboutHeaderSize(HDC hdc) {
    return {DpiScale(hdc, 480), DpiScale(hdc, 185) + DpiScale(hdc, kAboutCaptionDy)};
}

static void DrawSiporaAboutHeader(HDC hdc, Rect rect) {
    const int captionHeight = DpiScale(hdc, kAboutCaptionDy);
    const Rect artwork(rect.x, rect.y, rect.dx, rect.dy - captionHeight);
    HIGHCONTRASTW highContrast{sizeof(HIGHCONTRASTW)};
    const bool hc = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(highContrast), &highContrast, 0) &&
                    (highContrast.dwFlags & HCF_HIGHCONTRASTON);
    bool drewArtwork = false;
    if (!hc) {
        LoadedDataResource resource;
        const int id = artwork.dx > 624 ? IDR_SIPORA_ABOUT_HIDPI : IDR_SIPORA_ABOUT;
        if (LockDataResource(id, &resource)) {
            ByteSlice bytes((u8*)resource.data, resource.dataSize);
            if (auto* image = BitmapFromDataWin(bytes)) {
                Gdiplus::Graphics graphics(hdc);
                graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                drewArtwork = graphics.DrawImage(image, artwork.x, artwork.y, artwork.dx, artwork.dy) == Gdiplus::Ok;
                delete image;
            }
        }
    }
    SetTextColor(hdc, ThemeWindowTextColor());
    SetBkMode(hdc, TRANSPARENT);
    constexpr uint format = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX;
    HFONT captionFont = CreateSimpleFont(hdc, kRightTextFont, kRightTextFontSize);
    ScopedSelectObject font(hdc, captionFont);
    if (!drewArtwork) {
        HFONT titleFont = CreateSimpleFont(hdc, kSumatraTxtFont, kSumatraTxtFontSize);
        int titleHeight = HdcMeasureText(hdc, kAppName, titleFont).dy;
        int titleY = artwork.y + (artwork.dy - titleHeight - captionHeight) / 2;
        RECT title{artwork.x, titleY, artwork.x + artwork.dx, titleY + titleHeight};
        {
            ScopedSelectObject selectTitleFont(hdc, titleFont);
            DrawTextW(hdc, ToWStrTemp(kAppName), -1, &title, format);
        }
        RECT description{title.left, title.bottom, title.right, title.bottom + captionHeight};
        DrawTextW(hdc, L"A high-performance fork of SumatraPDF", -1, &description, format);
    }
    RECT caption{rect.x, rect.y + artwork.dy, rect.x + rect.dx, rect.y + rect.dy};
    DrawTextW(hdc, ToWStrTemp(GetAppVersionTemp()), -1, &caption, format);
}

/* Draws the about screen and remembers some state for hyperlinking.
   It transcribes the design I did in graphics software - hopeless
   to understand without seeing the design. */
static void DrawAbout(HWND hwnd, HDC hdc, Rect rect, Vec<StaticLink*>& staticLinks) {
    auto col = ThemeWindowTextColor();
    AutoDeletePen penBorder(CreatePen(PS_SOLID, ABOUT_LINE_OUTER_SIZE, col));
    AutoDeletePen penDivideLine(CreatePen(PS_SOLID, ABOUT_LINE_SEP_SIZE, col));
    col = ThemeWindowLinkColor();
    AutoDeletePen penLinkLine(CreatePen(PS_SOLID, ABOUT_LINE_SEP_SIZE, col));

    HFONT fontLeftTxt = CreateSimpleFont(hdc, kLeftTextFont, kLeftTextFontSize);
    HFONT fontRightTxt = CreateSimpleFont(hdc, kRightTextFont, kRightTextFontSize);

    ScopedSelectObject font(hdc, fontLeftTxt); /* Just to remember the orig font */

    Rect rc = ClientRect(hwnd);
    col = ThemeMainWindowBackgroundColor();
    AutoDeleteBrush brushAboutBg = CreateSolidBrush(col);
    FillRect(hdc, rc, brushAboutBg);

    /* render title */
    Rect titleRect(rect.TL(), CalcSiporaAboutHeaderSize(hdc));

    ScopedSelectObject brush(hdc, CreateSolidBrush(col), true);
    ScopedSelectObject pen(hdc, penBorder);
#ifndef ABOUT_USE_LESS_COLORS
    Rectangle(hdc, rect.x, rect.y + ABOUT_LINE_OUTER_SIZE, rect.x + rect.dx,
              rect.y + titleRect.dy + ABOUT_LINE_OUTER_SIZE);
#else
    Rect titleBgBand(0, rect.y, rc.dx, titleRect.dy);
    RECT rcLogoBg = titleBgBand.ToRECT();
    FillRect(hdc, &rcLogoBg, bgBrush);
    DrawLine(hdc, Rect(0, rect.y, rc.dx, 0));
    DrawLine(hdc, Rect(0, rect.y + titleRect.dy, rc.dx, 0));
#endif

    titleRect.Offset((rect.dx - titleRect.dx) / 2, 0);
    DrawSiporaAboutHeader(hdc, titleRect);

    /* render attribution box */
    col = ThemeWindowTextColor();
    SetTextColor(hdc, col);
    SetBkMode(hdc, TRANSPARENT);

#ifndef ABOUT_USE_LESS_COLORS
    Rectangle(hdc, rect.x, rect.y + titleRect.dy, rect.x + rect.dx, rect.y + rect.dy);
#endif

    /* render text on the left*/
    SelectObject(hdc, fontLeftTxt);
    uint fmt = DT_LEFT | DT_NOCLIP;
    for (AboutLayoutInfoEl* el = gAboutLayoutInfo; el->leftTxt; el++) {
        auto& pos = el->leftPos;
        HdcDrawText(hdc, el->leftTxt, pos, fmt);
    }

    /* render text on the right */
    SelectObject(hdc, fontRightTxt);
    SelectObject(hdc, penLinkLine);
    DeleteVecMembers(staticLinks);
    for (AboutLayoutInfoEl* el = gAboutLayoutInfo; el->leftTxt; el++) {
        bool hasUrl = CanAccessDisk() && el->url;
        if (hasUrl) {
            col = ThemeWindowLinkColor();
        } else {
            col = ThemeWindowTextColor();
        }
        SetTextColor(hdc, col);
        char* s = (char*)el->rightTxt;
        auto& pos = el->rightPos;
        HdcDrawText(hdc, s, pos, fmt);

        if (hasUrl) {
            int underlineY = pos.y + pos.dy - 3;
            DrawLine(hdc, Rect(pos.x, underlineY, pos.dx, 0));
            auto sl = new StaticLink(pos, el->url, el->url);
            staticLinks.Append(sl);
        }
    }

    SelectObject(hdc, penDivideLine);
    Rect divideLine(gAboutLayoutInfo[0].rightPos.x - DpiScale(hwnd, kAboutLeftRightSpaceDx), rect.y + titleRect.dy + 4,
                    0, rect.y + rect.dy - 4 - gAboutLayoutInfo[0].rightPos.y);
    DrawLine(hdc, divideLine);
}

static void UpdateAboutLayoutInfo(HWND hwnd, HDC hdc, Rect* rect) {
    HFONT fontLeftTxt = CreateSimpleFont(hdc, kLeftTextFont, kLeftTextFontSize);
    HFONT fontRightTxt = CreateSimpleFont(hdc, kRightTextFont, kRightTextFontSize);

    /* calculate minimal top box size */
    Size headerSize = CalcSiporaAboutHeaderSize(hdc);

    /* calculate left text dimensions */
    int leftLargestDx = 0;
    int leftDy = 0;
    uint fmt = DT_LEFT;
    for (AboutLayoutInfoEl* el = gAboutLayoutInfo; el->leftTxt; el++) {
        Size txtSize = HdcMeasureText(hdc, el->leftTxt, fmt, fontLeftTxt);
        el->leftPos.dx = txtSize.dx;
        el->leftPos.dy = txtSize.dy;

        if (el == &gAboutLayoutInfo[0]) {
            leftDy = el->leftPos.dy;
        } else {
            ReportIf(leftDy != el->leftPos.dy);
        }
        if (leftLargestDx < el->leftPos.dx) {
            leftLargestDx = el->leftPos.dx;
        }
    }

    /* calculate right text dimensions */
    int rightLargestDx = 0;
    int rightDy = 0;
    for (AboutLayoutInfoEl* el = gAboutLayoutInfo; el->leftTxt; el++) {
        char* s = (char*)el->rightTxt;
        Size txtSize = HdcMeasureText(hdc, s, fmt, fontRightTxt);
        el->rightPos.dx = txtSize.dx;
        el->rightPos.dy = txtSize.dy;

        if (el == &gAboutLayoutInfo[0]) {
            rightDy = el->rightPos.dy;
        } else {
            ReportIf(rightDy != el->rightPos.dy);
        }
        if (rightLargestDx < el->rightPos.dx) {
            rightLargestDx = el->rightPos.dx;
        }
    }

    int leftRightSpaceDx = DpiScale(hwnd, kAboutLeftRightSpaceDx);
    int marginDx = DpiScale(hwnd, kAboutMarginDx);
    int aboutTxtDy = DpiScale(hwnd, kAboutTxtDy);
    /* calculate total dimension and position */
    Rect minRect;
    minRect.dx = leftRightSpaceDx + leftLargestDx + ABOUT_LINE_SEP_SIZE + rightLargestDx + leftRightSpaceDx;
    if (minRect.dx < headerSize.dx) {
        minRect.dx = headerSize.dx;
    }
    minRect.dx += 2 * ABOUT_LINE_OUTER_SIZE + 2 * marginDx;

    minRect.dy = headerSize.dy;
    for (AboutLayoutInfoEl* el = gAboutLayoutInfo; el->leftTxt; el++) {
        minRect.dy += rightDy + aboutTxtDy;
    }
    minRect.dy += 2 * ABOUT_LINE_OUTER_SIZE + 4;

    Rect rc = ClientRect(hwnd);
    minRect.x = (rc.dx - minRect.dx) / 2;
    minRect.y = (rc.dy - minRect.dy) / 2;

    if (rect) {
        *rect = minRect;
    }

    /* calculate text positions */
    int linePosX = ABOUT_LINE_OUTER_SIZE + marginDx + leftLargestDx + leftRightSpaceDx;
    int currY = minRect.y + headerSize.dy + 4;
    for (AboutLayoutInfoEl* el = gAboutLayoutInfo; el->leftTxt; el++) {
        el->leftPos.x = minRect.x + linePosX - leftRightSpaceDx - el->leftPos.dx;
        el->leftPos.y = currY + (rightDy - leftDy) / 2;
        el->rightPos.x = minRect.x + linePosX + leftRightSpaceDx;
        el->rightPos.y = currY;
        currY += rightDy + aboutTxtDy;
    }
}

static void OnPaintAbout(HWND hwnd) {
    PAINTSTRUCT ps;
    Rect rc;
    HDC hdc = BeginPaint(hwnd, &ps);
    SetLayout(hdc, LAYOUT_LTR);
    UpdateAboutLayoutInfo(hwnd, hdc, &rc);
    DrawAbout(hwnd, hdc, rc, gStaticLinks);
    EndPaint(hwnd, &ps);
}

static void OnSizeAbout(HWND hwnd) {
    // TODO: do I need anything here?
}

// Inside Windows' move loop (a drag), which sets the window's size itself when the DPI changes.
static bool gAboutInMoveLoop = false;
static bool gAboutRefitAfterMove = false;

// The client size the About content needs at the window's DPI.
static Size AboutClientSize(HWND hwnd) {
    Rect rc;
    HDC hdc = GetDC(hwnd);
    SetLayout(hdc, LAYOUT_LTR);
    UpdateAboutLayoutInfo(hwnd, hdc, &rc);
    ReleaseDC(hwnd, hdc);
    int rectPadding = DpiScale(hwnd, kAboutRectPadding);
    rc.Inflate(rectPadding, rectPadding);
    return {rc.dx, rc.dy};
}

// Lays out the About content at the window's current DPI and resizes the window to fit it, with its top-left corner
// at `topLeft`, kept inside the work area of the window's monitor.
static void FitAboutWindowToContent(HWND hwnd, Point topLeft) {
    Size rc = AboutClientSize(hwnd);

    // The frame size can change with the DPI, so measure it again after the first resize.
    for (int pass = 0; pass < 2; pass++) {
        Rect wRc = WindowRect(hwnd);
        Rect cRc = ClientRect(hwnd);
        if (pass > 0 && cRc.dx == rc.dx && cRc.dy == rc.dy) {
            break;
        }
        int dx = wRc.dx + rc.dx - cRc.dx;
        int dy = wRc.dy + rc.dy - cRc.dy;
        Rect work = GetWorkAreaRect(WindowRect(hwnd), hwnd);
        int x = std::max(work.x, std::min(topLeft.x, work.x + work.dx - dx));
        int y = std::max(work.y, std::min(topLeft.y, work.y + work.dy - dy));
        MoveWindow(hwnd, x, y, dx, dy, TRUE);
    }
}

static void OpenShippedNotices() {
    if (!CanAccessDisk()) {
        return;
    }
    static constexpr struct {
        int id;
        const char* title;
    } notices[] = {
#define SIPORA_NOTICE(id, title, file) {id, title},
#include "SiporaNotices.inc"
#undef SIPORA_NOTICE
    };
    str::Str contents;
    contents.Append(kAppName " open-source notices\r\n");
    for (const auto& notice : notices) {
        LoadedDataResource data;
        if (!LockDataResource(notice.id, &data)) {
            return;
        }
        contents.AppendFmt("\r\n---- %s ----\r\n\r\n", notice.title);
        contents.AppendSlice(ByteSlice((const u8*)data.data, (size_t)data.dataSize));
        contents.Append("\r\n");
    }
    TempStr dir = GetNotImportantDataDirTemp();
    if (dir && dir::CreateAll(dir)) {
        TempStr file = path::JoinTemp(dir, SIPORA_NOTICES_FILE);
        if (file::WriteFile(file, contents.AsByteSlice())) {
            LaunchFileIfExists(file);
        }
    }
}

bool OpenLocalAboutLink(const char* url) {
    if (str::Eq(url, SIPORA_NOTICES_FILE)) {
        OpenShippedNotices();
        return true;
    }
    if (str::Eq(url, kAboutManualPage) || str::Eq(url, kAboutSupportPage)) {
        OpenManualAtFile(url);
        return true;
    }
    return false;
}

static void CopyAboutInfoToClipboard() {
    str::Str info(512);
    info.Append(GetBuildInfoTemp());
    info.Append("\r\n");
    // concatenate all the information into a single string
    // (cf. CopyPropertiesToClipboard in SumatraProperties.cpp)
    int maxLen = 0;
    for (AboutLayoutInfoEl* el = gAboutLayoutInfo; el->leftTxt; el++) {
        maxLen = std::max(maxLen, str::Leni(el->leftTxt));
    }
    for (AboutLayoutInfoEl* el = gAboutLayoutInfo; el->leftTxt; el++) {
        for (int i = maxLen - str::Leni(el->leftTxt); i > 0; i--) {
            info.AppendChar(' ');
        }
        info.AppendFmt("%s: %s\r\n", el->leftTxt, el->url ? el->url : el->rightTxt);
    }
    CopyTextToClipboard(info.LendData());
}

TempStr GetStaticLinkAtTemp(Vec<StaticLink*>& staticLinks, int x, int y, StaticLink** linkOut) {
    if (!CanAccessDisk()) {
        return nullptr;
    }

    Point pt(x, y);
    for (int i = 0; i < staticLinks.Size(); i++) {
        if (staticLinks.at(i)->rect.Contains(pt)) {
            auto link = staticLinks.At(i);
            if (linkOut) {
                *linkOut = link;
            }
            return str::DupTemp(link->target);
        }
    }

    return nullptr;
}

static void CreateInfotipForLink(StaticLink* linkInfo) {
    if (gAboutTooltip != nullptr) {
        return;
    }

    Tooltip::CreateArgs args;
    args.parent = gHwndAbout;
    args.font = GetAppFont();
    args.isRtl = IsUIRtl();

    gAboutTooltip = new Tooltip();
    gAboutTooltip->Create(args);
    gAboutTooltip->SetSingle(linkInfo->tooltip, linkInfo->rect, false);
}

static void DeleteInfotip() {
    if (gAboutTooltip == nullptr) {
        return;
    }
    // gAboutTooltip->Hide();
    delete gAboutTooltip;
    gAboutTooltip = nullptr;
}

LRESULT CALLBACK WndProcAbout(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    const char* url;
    Point pt;

    int x = GET_X_LPARAM(lp);
    int y = GET_Y_LPARAM(lp);
    switch (msg) {
        case WM_CREATE:
            ReportIf(gHwndAbout);
            if (UseDarkModeLib()) {
                DarkMode::setDarkTitleBarEx(hwnd, true);
            }
            break;

        case WM_ERASEBKGND:
            // do nothing, helps to avoid flicker
            return TRUE;

        case WM_SIZE:
            OnSizeAbout(hwnd);
            break;

        case WM_ENTERSIZEMOVE:
            gAboutInMoveLoop = true;
            break;

        case WM_EXITSIZEMOVE:
            gAboutInMoveLoop = false;
            if (gAboutRefitAfterMove) {
                gAboutRefitAfterMove = false;
                Rect wRc = WindowRect(hwnd);
                FitAboutWindowToContent(hwnd, Point(wRc.x, wRc.y));
                InvalidateRect(hwnd, nullptr, TRUE);
            }
            break;

        case WM_GETDPISCALEDSIZE: {
            // Tell Windows the size the content needs at the new DPI, so a drag keeps the window that size.
            Size client;
            {
                ScopedDpiOverride newScale(hwnd, (int)wp);
                client = AboutClientSize(hwnd);
            }
            *(SIZE*)lp = DpiWindowSizeForClient(hwnd, client.dx, client.dy, (int)wp);
            return TRUE;
        }

        case WM_DPICHANGED: {
            // Moved to a monitor with a different scale. During a drag, take the size Windows suggests (from
            // WM_GETDPISCALEDSIZE) and fit the window exactly when the drag ends; otherwise fit it now, keeping the
            // top-left corner Windows suggests.
            const RECT* suggested = (const RECT*)lp;
            DeleteInfotip();
            if (gAboutInMoveLoop) {
                SetWindowPos(hwnd, nullptr, suggested->left, suggested->top, suggested->right - suggested->left,
                             suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
                gAboutRefitAfterMove = true;
            } else {
                FitAboutWindowToContent(hwnd, Point(suggested->left, suggested->top));
            }
            InvalidateRect(hwnd, nullptr, TRUE);
            return 0;
        }

        case WM_PAINT:
            OnPaintAbout(hwnd);
            break;

        case WM_SETCURSOR:
            pt = HwndGetCursorPos(hwnd);
            if (!pt.IsEmpty()) {
                StaticLink* linkInfo;
                if (GetStaticLinkAtTemp(gStaticLinks, pt.x, pt.y, &linkInfo)) {
                    CreateInfotipForLink(linkInfo);
                    SetCursorCached(IDC_HAND);
                    return TRUE;
                }
            }
            DeleteInfotip();
            return DefWindowProc(hwnd, msg, wp, lp);

        case WM_LBUTTONDOWN: {
            url = GetStaticLinkAtTemp(gStaticLinks, x, y, nullptr);
            str::ReplaceWithCopy(&gClickedURL, url);
        } break;

        case WM_LBUTTONUP:
            url = GetStaticLinkAtTemp(gStaticLinks, x, y, nullptr);
            if (url && str::Eq(url, gClickedURL) && !OpenLocalAboutLink(url)) {
                SumatraLaunchBrowser(url);
            }
            break;

        case WM_CHAR:
            if (VK_ESCAPE == wp) {
                DestroyWindow(hwnd);
            }
            break;

        case WM_COMMAND:
            if (CmdCopySelection == LOWORD(wp)) {
                CopyAboutInfoToClipboard();
            }
            break;

        case WM_DESTROY:
            DeleteInfotip();
            ReportIf(!gHwndAbout);
            gHwndAbout = nullptr;
            gAboutInMoveLoop = false;
            gAboutRefitAfterMove = false;
            break;

        default:
            return DefWindowProc(hwnd, msg, wp, lp);
    }
    return 0;
}

constexpr const WCHAR* kAboutClassName = L"SUMATRA_PDF_ABOUT";

void ShowAboutWindow(MainWindow* win) {
    if (gHwndAbout) {
        SetActiveWindow(gHwndAbout);
        return;
    }

    if (!gAtomAbout) {
        WNDCLASSEX wcex;
        FillWndClassEx(wcex, kAboutClassName, WndProcAbout);
        HMODULE h = GetModuleHandleW(nullptr);
        wcex.hIcon = LoadIcon(h, MAKEINTRESOURCE(GetAppIconID()));
        gAtomAbout = RegisterClassEx(&wcex);
        ReportIf(!gAtomAbout);
    }

    TempWStr title = ToWStrTemp(_TRA("About SiporaPDF"));
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    // Create the dialog on the parent window's monitor so layout and painting use the same DPI.
    const Rect owner = WindowRect(win->hwndFrame);
    const Point center(owner.x + owner.dx / 2, owner.y + owner.dy / 2);
    HINSTANCE h = GetModuleHandleW(nullptr);
    gHwndAbout = CreateWindowExW(0, kAboutClassName, title, style, center.x, center.y, 1, 1, win->hwndFrame,
                                 nullptr, h, nullptr);
    if (!gHwndAbout) {
        return;
    }

    HwndSetRtl(gHwndAbout, IsUIRtl());

    // size the new window to its content, then centre it on the main window
    FitAboutWindowToContent(gHwndAbout, center);
    HwndPositionInCenterOf(gHwndAbout, win->hwndFrame);
    ShowWindow(gHwndAbout, SW_SHOW);
}

void DrawAboutPage(MainWindow* win, HDC hdc) {
    Rect rc = ClientRect(win->hwndCanvas);
    UpdateAboutLayoutInfo(win->hwndCanvas, hdc, &rc);
    DrawAbout(win->hwndCanvas, hdc, rc, win->staticLinks);
    if (HasPermission(Perm::SavePreferences | Perm::DiskAccess) && gGlobalPrefs->rememberOpenedFiles) {
        Rect rect = DrawHideFrequentlyReadLink(win->hwndCanvas, hdc, _TRA("Show frequently read"));
        auto sl = new StaticLink(rect, kLinkShowList);
        win->staticLinks.Append(sl);
    }
}

/* alternate static page to display when no document is loaded */

constexpr int kThumbsMaxCols = 5;
constexpr int kThumbsSeparatorDy = 2;
constexpr int kThumbsBorderDx = 1;
#define kThumbsMarginLeft DpiScale(hdc, 40)
#define kThumbsMarginRight DpiScale(hdc, 40)
#define kThumbsMarginTop DpiScale(hdc, 50)
#define kThumbsMarginBottom DpiScale(hdc, 40)
#define kThumbsSpaceBetweenX DpiScale(hdc, 38)
#define kThumbsSpaceBetweenY DpiScale(hdc, 58)
#define kThumbsBottomBoxDy DpiScale(hdc, 50)

struct ThumbnailLayout {
    Rect rcPage;
    Size szThumb;
    Rect rcText;
    FileState* fs = nullptr; // info needed to draw the thumbnail
    StaticLink* sl = nullptr;
    // the tile's whole area, the copy of the document it shows, and the
    // last-view picture shown instead of the thumbnail (while hovered)
    Rect rcTile;
    int copyId = 0;
    RenderedBitmap* lastView = nullptr;
};

struct HomePageLayout {
    // args in
    HWND hwnd = nullptr;
    HDC hdc = nullptr;
    Rect rc;
    MainWindow* win = nullptr;

    Rect rcAppWithVer; // SumatraPDF colorful text + version
    Rect rcLine;       // line under bApp
    Rect rcIconOpen;

    HIMAGELIST himlOpen = nullptr;
    VirtWndText* freqRead = nullptr;
    VirtWndText* openDoc = nullptr;
    VirtWndText* hideShowFreqRead = nullptr;
    Vec<ThumbnailLayout> thumbnails; // info for each thumbnail
    ThumbnailControls thumbControls;

    ~HomePageLayout();
};

HomePageLayout::~HomePageLayout() {
    delete freqRead;
    delete openDoc;
}

constexpr int kOpenDocumentYShift = 7;

void LayoutHomePage(HomePageLayout& l) {
    Vec<FileState*> fileStates;
    if (gGlobalPrefs->homePageSortByFrequentlyRead) {
        gFileHistory.GetFrequencyOrder(fileStates);
    } else {
        gFileHistory.GetRecentlyOpenedOrder(fileStates);
    }
    auto hwnd = l.hwnd;
    auto hdc = l.hdc;
    auto rc = l.rc;
    auto win = l.win;

    bool isRtl = IsUIRtl();
    HFONT fontText = CreateSimpleFont(hdc, "Segoe UI", 14);
    HFONT hdrFont = CreateSimpleFont(hdc, "Segoe UI", 24);

    Size sz = CalcSumatraVersionSize(hdc);
    {
        Rect& r = l.rcAppWithVer;
        r.x = rc.dx - sz.dx - 3;
        r.y = 0;
        r.SetSize(sz);
    }

    l.rcLine = {0, sz.dy, rc.dx, 0};

    Rect& titleBox = l.rcAppWithVer;
    rc.SubTB(titleBox.dy, 0);

    int dx =
        (rc.dx - kThumbsMarginLeft - kThumbsMarginRight + kThumbsSpaceBetweenX) / (kThumbnailDx + kThumbsSpaceBetweenX);
    int thumbsCols = limitValue(dx, 1, kThumbsMaxCols);
    int dy =
        (rc.dy - kThumbsMarginTop - kThumbsMarginBottom + kThumbsSpaceBetweenY) / (kThumbnailDy + kThumbsSpaceBetweenY);
    int thumbsRows = std::min(dy, kFileHistoryMaxFrequent / thumbsCols);
    int x = rc.x + kThumbsMarginLeft +
            (rc.dx - thumbsCols * kThumbnailDx - (thumbsCols - 1) * kThumbsSpaceBetweenX - kThumbsMarginLeft -
             kThumbsMarginRight) /
                2;
    rc.y = 0;
    Point ptOff(x, rc.y + kThumbsMarginTop);
    if (ptOff.x < DpiScale(hdc, kInnerPadding)) {
        ptOff.x = DpiScale(hdc, kInnerPadding);
    } else if (fileStates.size() == 0) {
        ptOff.x = kThumbsMarginLeft;
    }

    const char* txt = _TRA("Recently Opened");
    if (gGlobalPrefs->homePageSortByFrequentlyRead) {
        txt = _TRA("Frequently Read");
    }
    VirtWndText* hdr = new VirtWndText(hwnd, txt, hdrFont);
    l.freqRead = hdr;
    hdr->isRtl = isRtl;
    Size txtSize = hdr->GetIdealSize(true);

    Rect rcHdr(ptOff.x, rc.y + (kThumbsMarginTop - txtSize.dy) / 2, txtSize.dx, txtSize.dy);
    if (isRtl) {
        rcHdr.x = rc.dx - ptOff.x - rcHdr.dx;
    }
    hdr->SetBounds(rcHdr);

    /* "Open a document" link next to header */
    l.himlOpen = (HIMAGELIST)SendMessageW(win->hwndToolbar, TB_GETIMAGELIST, 0, 0);
    Rect rcIconOpen(0, 0, 0, 0);
    ImageList_GetIconSize(l.himlOpen, &rcIconOpen.dx, &rcIconOpen.dy);

    txt = _TRA("Open a document...");
    auto openDoc = new VirtWndText(hwnd, txt, fontText);
    openDoc->isRtl = isRtl;
    openDoc->withUnderline = true;
    txtSize = openDoc->GetIdealSize(true);

    int openDocSpacing = DpiScale(hdc, 16);
    rcIconOpen.x = rcHdr.x + rcHdr.dx + openDocSpacing;
    rcIconOpen.y = rcHdr.y + rcHdr.dy - rcIconOpen.dy - kOpenDocumentYShift + 3;
    if (isRtl) {
        rcIconOpen.x = rcHdr.x - openDocSpacing - rcIconOpen.dx;
    }
    l.rcIconOpen = rcIconOpen;

    Rect rcOpenDoc(rcIconOpen.x + rcIconOpen.dx + 3, rcHdr.y + rcHdr.dy - txtSize.dy - kOpenDocumentYShift, txtSize.dx,
                   txtSize.dy);
    if (isRtl) {
        rcOpenDoc.x = rcIconOpen.x - rcOpenDoc.dx - 3;
    }
    openDoc->SetBounds(rcOpenDoc);

    rcOpenDoc = rcOpenDoc.Union(rcIconOpen);
    {
        // "Save thumbnails" and "Clear thumbnails" end at the right edge of the grid, after
        // "Open a document...". Without room on the header row, they get a row of their own
        // under the header and the grid moves down. Positions are measured from the leading
        // edge and mirrored for right-to-left layouts.
        Size ctl = MeasureThumbnailControls(hdc, fontText);
        int gridDx = thumbsCols * kThumbnailDx + (thumbsCols - 1) * kThumbsSpaceBetweenX;
        int openEnd = isRtl ? rc.dx - rcOpenDoc.x : rcOpenDoc.x + rcOpenDoc.dx;
        int start = std::max(ptOff.x + gridDx - ctl.dx, openEnd + DpiScale(hdc, 24));
        int ctlY = rcHdr.y + rcHdr.dy - txtSize.dy - kOpenDocumentYShift;
        int ctlDy = txtSize.dy;
        if (start + ctl.dx > rc.dx - DpiScale(hdc, kInnerPadding)) {
            start = ptOff.x;
            ctlY = rcHdr.y + rcHdr.dy + DpiScale(hdc, 6);
            ctlDy = ctl.dy;
            int gridY = ctlY + ctlDy + DpiScale(hdc, 16);
            if (gridY > ptOff.y) {
                ptOff.y = gridY;
                int rows = (rc.dy - ptOff.y - kThumbsMarginBottom + kThumbsSpaceBetweenY) /
                           (kThumbnailDy + kThumbsSpaceBetweenY);
                thumbsRows = limitValue(rows, 0, thumbsRows);
            }
        }
        int ctlX = isRtl ? rc.dx - start - ctl.dx : start;
        l.thumbControls = LayoutThumbnailControls(win, hdc, fontText, ctlX, ctlY, ctlDy, isRtl);
    }
    rcOpenDoc.Inflate(10, 10);
    l.openDoc = openDoc;
    auto sl = new StaticLink(rcOpenDoc, kLinkOpenFile);
    win->staticLinks.Append(sl);

    // one tile per copy of a document
    Vec<FileState*> tileStates;
    Vec<int> tileCopies;
    for (FileState* fs : fileStates) {
        AppendDocCopyTiles(fs, tileStates, tileCopies);
    }
    int nFiles = tileStates.Size();
    for (int row = 0; row < thumbsRows; row++) {
        for (int col = 0; col < thumbsCols; col++) {
            if (row * thumbsCols + col >= nFiles) {
                // no more files to display
                thumbsRows = col > 0 ? row + 1 : row;
                break;
            }
            int idx = row * thumbsCols + col;
            ThumbnailLayout& thumb = *l.thumbnails.AppendBlanks(1);
            FileState* fs = tileStates.at(idx);
            thumb.fs = fs;
            thumb.copyId = tileCopies.at(idx);

            Rect rcPage(ptOff.x + col * (kThumbnailDx + kThumbsSpaceBetweenX),
                        ptOff.y + row * (kThumbnailDy + kThumbsSpaceBetweenY), kThumbnailDx, kThumbnailDy);
            if (isRtl) {
                rcPage.x = rc.dx - rcPage.x - rcPage.dx;
            }
            Rect rcTile = rcPage;
            thumb.rcTile = rcTile;
            RenderedBitmap* thumbImg = gGlobalPrefs->saveThumbnails ? LoadThumbnail(fs) : nullptr;
            if (thumbImg) {
                Size szThumb = thumbImg->GetSize();
                if (szThumb.dx != kThumbnailDx || szThumb.dy != kThumbnailDy) {
                    rcPage.dy = szThumb.dy * kThumbnailDx / szThumb.dx;
                    rcPage.y += kThumbnailDy - rcPage.dy;
                }
                thumb.szThumb = szThumb;
            }
            // the area under the pointer does not change with the picture shown
            Rect rcArea = rcTile.Union(rcPage);
            // all the tiles of the document under the pointer show their last views
            const char* hover = win->homeHoverPath.Get();
            if (hover && str::EqI(hover, fs->filePath)) {
                thumb.lastView = GetLastViewPicture(fs, thumb.copyId);
            }
            if (thumb.lastView) {
                rcPage = FitLastViewInTile(rcTile, thumb.lastView->GetSize());
            }
            thumb.rcPage = rcPage;
            int iconSpace = DpiScale(hdc, 20);
            Rect rcText(rcTile.x + iconSpace, rcTile.y + rcTile.dy + 3, rcTile.dx - iconSpace, iconSpace);
            if (isRtl) {
                rcText.x -= iconSpace;
            }
            thumb.rcText = rcText;
            char* path = fs->filePath;
            thumb.sl = new StaticLink(rcText.Union(rcArea), path, path);
            thumb.sl->copyId = thumb.copyId;
            win->staticLinks.Append(thumb.sl);
        }
    }

}

static void GetFileStateIcon(FileState* fs) {
    if (fs->himl) {
        return;
    }
    SHFILEINFO sfi{};
    sfi.iIcon = -1;
    uint flags = SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES;
    WCHAR* filePathW = ToWStrTemp(fs->filePath);
    fs->himl = (HIMAGELIST)SHGetFileInfoW(filePathW, 0, &sfi, sizeof(sfi), flags);
    fs->iconIdx = sfi.iIcon;
}

static void DrawHomePageLayout(const HomePageLayout& l) {
    bool isRtl = IsUIRtl();
    auto hdc = l.hdc;
    auto win = l.win;
    auto textColor = ThemeWindowTextColor();
    auto backgroundColor = ThemeMainWindowBackgroundColor();

    {
        Rect rc = ClientRect(win->hwndCanvas);
        auto color = ThemeMainWindowBackgroundColor();
        FillRect(hdc, rc, color);
    }

    if (false) {
        const Rect& r = l.rcAppWithVer;
        DrawSumatraVersion(hdc, r);
    }

    auto color = ThemeWindowTextColor();
    if (false) {
        ScopedSelectObject pen(hdc, CreatePen(PS_SOLID, 1, color), true);
        DrawLine(hdc, l.rcLine);
    }
    HFONT fontText = CreateSimpleFont(hdc, "Segoe UI", 14);

    AutoDeletePen penThumbBorder(CreatePen(PS_SOLID, kThumbsBorderDx, color));
    color = ThemeWindowLinkColor();
    AutoDeletePen penLinkLine(CreatePen(PS_SOLID, 1, color));

    SelectObject(hdc, penThumbBorder);
    SetBkMode(hdc, TRANSPARENT);
    color = ThemeWindowTextColor();
    SetTextColor(hdc, color);

    l.freqRead->Paint(hdc);
    DrawThumbnailControls(hdc, l.thumbControls, fontText, isRtl);
    SelectObject(hdc, GetStockBrush(NULL_BRUSH));

    for (const ThumbnailLayout& thumb : l.thumbnails) {
        FileState* fs = thumb.fs;
        const Rect& page = thumb.rcPage;

        GetFileStateIcon(fs);
        RenderedBitmap* thumbImg = gGlobalPrefs->saveThumbnails ? LoadThumbnail(fs) : nullptr;
        if (thumb.lastView) {
            DrawLastViewTile(hdc, page, thumb.lastView);
            RoundRect(hdc, page.x, page.y, page.x + page.dx, page.y + page.dy, 10, 10);
        } else if (!thumbImg) {
            // no picture: a plain tile with the file type's icon instead of an empty frame
            DrawFileTypeTile(hdc, page, fs->iconIdx);
        } else {
            HRGN clip = CreateRoundRectRgn(page.x, page.y, page.x + page.dx, page.y + page.dy, 10, 10);
            SelectClipRgn(hdc, clip);
            // note: we used to invert bitmaps in dark theme but that doesn't
            // make sense for thumbnails
            RenderedBitmap* clone = nullptr; // state->thumbnail->Clone();
            if (clone) {
                UpdateBitmapColors(clone->GetBitmap(), textColor, backgroundColor);
                clone->Blit(hdc, page);
                delete clone;
            } else {
                thumbImg->Blit(hdc, page);
            }
            SelectClipRgn(hdc, nullptr);
            DeleteObject(clip);
            RoundRect(hdc, page.x, page.y, page.x + page.dx, page.y + page.dy, 10, 10);
        }

        const Rect& rect = thumb.rcText;
        char* path = fs->filePath;
        TempStr fileName = path::GetBaseNameTemp(path);
        UINT fmt = DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX | (isRtl ? DT_RIGHT : DT_LEFT);
        HdcDrawText(hdc, fileName, rect, fmt, fontText);

        const Rect& tile = thumb.rcTile;
        int x = isRtl ? tile.x + tile.dx - DpiScale(hdc, 16) : tile.x;
        ImageList_Draw(fs->himl, fs->iconIdx, hdc, x, rect.y, ILD_TRANSPARENT);
    }

    color = ThemeWindowLinkColor();
    SetTextColor(hdc, color);
    SelectObject(hdc, penLinkLine);

    int x = l.rcIconOpen.x;
    int y = l.rcIconOpen.y;
    int openIconIdx = 0;
    ImageList_Draw(l.himlOpen, openIconIdx, hdc, x, y, ILD_NORMAL);

    l.openDoc->Paint(hdc);

    if (false) {
        Rect rcFreqRead = DrawHideFrequentlyReadLink(win->hwndCanvas, hdc, _TRA("Hide frequently read"));
        auto sl = new StaticLink(rcFreqRead, kLinkHideList);
        win->staticLinks.Append(sl);
    }

}

void DrawHomePage(MainWindow* win, HDC hdc) {
    HWND hwnd = win->hwndFrame;
    DeleteVecMembers(win->staticLinks);

    HomePageLayout l;
    l.rc = ClientRect(win->hwndCanvas);
    l.hdc = hdc;
    l.hwnd = hwnd;
    l.win = win;
    LayoutHomePage(l);

    DrawHomePageLayout(l);
}
