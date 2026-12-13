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
#include "SiporaHomeOrder.h"
#include "SiporaHomePage.h"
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
    if (HasPermission(Perm::SavePreferences | Perm::DiskAccess)) {
        Rect rect = DrawHideFrequentlyReadLink(win->hwndCanvas, hdc, _TRA("Show frequently read"));
        auto sl = new StaticLink(rect, kLinkShowList);
        win->staticLinks.Append(sl);
    }
}

/* alternate static page to display when no document is loaded */

constexpr int kThumbsBorderDx = 1;
#define kThumbsMarginLeft DpiScale(hdc, kHomeMarginLeft)
#define kThumbsMarginRight DpiScale(hdc, kHomeMarginRight)
#define kThumbsMarginTop DpiScale(hdc, kHomeMarginTop)
#define kThumbsMarginBottom DpiScale(hdc, kHomeMarginBottom)
#define kThumbsSpaceBetweenX DpiScale(hdc, kHomeSpaceX)
#define kThumbsSpaceBetweenY DpiScale(hdc, kHomeSpaceY)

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
    // drawn lying flat with the pin mark, else with a shadow
    bool pinnedLook = false;
    // where a dragged tile would be dropped (no document)
    bool placeholder = false;
    // the tile being dragged, drawn under the pointer
    bool dragged = false;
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

static HomeGridMetrics GetHomeGridMetrics(HDC hdc, Rect rc, int gridTop) {
    HomeGridMetrics m;
    m.clientDx = rc.dx;
    m.clientDy = rc.dy;
    m.gridTop = gridTop;
    m.marginLeft = kThumbsMarginLeft;
    m.marginRight = kThumbsMarginRight;
    m.marginBottom = kThumbsMarginBottom;
    m.tileDx = DpiScale(hdc, kHomeTileDx);
    m.tileDy = DpiScale(hdc, kHomeTileDy);
    m.spaceX = kThumbsSpaceBetweenX;
    m.spaceY = kThumbsSpaceBetweenY;
    return m;
}

// Sets up one tile showing `tile` in the picture area rcTile: its thumbnail (or
// last-view picture while hovered) and label.
static void LayoutTile(HomePageLayout& l, ThumbnailLayout& thumb, const HomeTileRef& tile, Rect rcTile, bool hover) {
    auto hdc = l.hdc;
    bool isRtl = IsUIRtl();
    FileState* fs = tile.fs;
    thumb.fs = fs;
    thumb.copyId = tile.copyId;
    thumb.pinnedLook = tile.pinned;
    thumb.rcTile = rcTile;
    Rect rcPage = rcTile;
    RenderedBitmap* thumbImg = gGlobalPrefs->saveThumbnails ? LoadThumbnail(fs) : nullptr;
    if (thumbImg) {
        Size szThumb = thumbImg->GetSize();
        if (szThumb.dx != rcTile.dx || szThumb.dy != rcTile.dy) {
            rcPage.dy = std::min(rcTile.dy, szThumb.dy * rcTile.dx / std::max(1, szThumb.dx));
            rcPage.y += rcTile.dy - rcPage.dy;
        }
        thumb.szThumb = szThumb;
    }
    // all the tiles of the document under the pointer show their last views
    const char* hoverPath = l.win->homeHoverPath.Get();
    if (hover && hoverPath && str::EqI(hoverPath, fs->filePath)) {
        thumb.lastView = GetLastViewPicture(fs, thumb.copyId);
    }
    if (thumb.lastView) {
        rcPage = FitLastViewInTile(rcTile, thumb.lastView->GetSize());
    }
    thumb.rcPage = rcPage;
    int iconSpace = DpiScale(hdc, 20);
    Rect rcText(rcTile.x + iconSpace, rcTile.y + rcTile.dy + DpiScale(hdc, 8), rcTile.dx - iconSpace, iconSpace);
    if (isRtl) {
        rcText.x -= iconSpace;
    }
    thumb.rcText = rcText;
}

void LayoutHomePage(HomePageLayout& l) {
    auto hwnd = l.hwnd;
    auto hdc = l.hdc;
    auto rc = l.rc;
    auto win = l.win;

    // the tiles in display order; while one is dragged, the others with a
    // placeholder (-1) where it would be dropped
    Vec<HomeTileRef> tiles;
    GetHomeTilesInOrder(tiles);
    HomeDragState* drag = GetHomeDragState(win);
    drag->areas.Reset();
    drag->paths.Reset();
    drag->copies.Reset();
    int draggedIdx = -1;
    if (drag->dragging) {
        for (int i = 0; i < tiles.Size(); i++) {
            if (str::EqI(tiles[i].fs->filePath, drag->dragPath) && tiles[i].copyId == drag->dragCopy) {
                draggedIdx = i;
                break;
            }
        }
        if (draggedIdx < 0) {
            CancelHomeTileDrag(win);
        }
    }
    Vec<int> entries;
    for (int i = 0; i < tiles.Size(); i++) {
        if (i != draggedIdx) {
            entries.Append(i);
        }
    }
    if (draggedIdx >= 0) {
        int pinnedOthers = 0;
        for (int i : entries) {
            if (tiles[i].pinned) {
                pinnedOthers++;
            }
        }
        drag->slot = limitValue(drag->slot, 0, entries.Size());
        drag->dropPins = HomeDropPins(pinnedOthers, tiles[draggedIdx].pinned, drag->slot);
        entries.InsertAt(drag->slot, -1);
    }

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
    rc.y = 0;

    HomeGridMetrics metrics = GetHomeGridMetrics(hdc, rc, rc.y + kThumbsMarginTop);
    int nEntries = entries.Size();
    HomeGrid grid = LayoutHomeGrid(metrics, nEntries);
    auto gridLeft = [&](const HomeGrid& g) {
        int x = g.x;
        if (x < DpiScale(hdc, kInnerPadding)) {
            x = DpiScale(hdc, kInnerPadding);
        } else if (nEntries == 0) {
            x = kThumbsMarginLeft;
        }
        return x;
    };
    Point ptOff(gridLeft(grid), metrics.gridTop);

    const char* txt = _TRA("Recently Opened");
    if (gGlobalPrefs->homePageSortByFrequentlyRead) {
        txt = _TRA("Frequently Read");
    }
    VirtWndText* hdr = new VirtWndText(hwnd, txt, hdrFont);
    l.freqRead = hdr;
    hdr->isRtl = isRtl;
    Size txtSize = hdr->GetIdealSize(true);
    Size hdrSize = txtSize;

    /* "Open a document" link next to header */
    l.himlOpen = (HIMAGELIST)SendMessageW(win->hwndToolbar, TB_GETIMAGELIST, 0, 0);
    Rect iconOpenSize(0, 0, 0, 0);
    ImageList_GetIconSize(l.himlOpen, &iconOpenSize.dx, &iconOpenSize.dy);

    txt = _TRA("Open a document...");
    auto openDoc = new VirtWndText(hwnd, txt, fontText);
    openDoc->isRtl = isRtl;
    openDoc->withUnderline = true;
    Size openSize = openDoc->GetIdealSize(true);
    int openDocSpacing = DpiScale(hdc, 16);

    // the header line starts at the grid's leading edge
    Rect rcHdr, rcIconOpen, rcOpenDoc;
    auto layoutHeader = [&]() {
        rcHdr = Rect(ptOff.x, rc.y + (kThumbsMarginTop - hdrSize.dy) / 2, hdrSize.dx, hdrSize.dy);
        if (isRtl) {
            rcHdr.x = rc.dx - ptOff.x - rcHdr.dx;
        }
        rcIconOpen = iconOpenSize;
        rcIconOpen.x = rcHdr.x + rcHdr.dx + openDocSpacing;
        rcIconOpen.y = rcHdr.y + rcHdr.dy - rcIconOpen.dy - kOpenDocumentYShift + 3;
        if (isRtl) {
            rcIconOpen.x = rcHdr.x - openDocSpacing - rcIconOpen.dx;
        }
        rcOpenDoc = Rect(rcIconOpen.x + rcIconOpen.dx + 3, rcHdr.y + rcHdr.dy - openSize.dy - kOpenDocumentYShift,
                         openSize.dx, openSize.dy);
        if (isRtl) {
            rcOpenDoc.x = rcIconOpen.x - rcOpenDoc.dx - 3;
        }
    };
    layoutHeader();

    {
        // The controls end at the right edge of the grid, after "Open a document...".
        // Without room on the header row, they get a row of their own under the
        // header and the grid moves down. Positions are measured from the leading
        // edge and mirrored for right-to-left layouts.
        Size ctl = MeasureThumbnailControls(hdc, fontText);
        auto gridDx = [&](const HomeGrid& g) { return g.cols * metrics.tileDx + (g.cols - 1) * metrics.spaceX; };
        Rect openArea = rcOpenDoc.Union(rcIconOpen);
        int openEnd = isRtl ? rc.dx - openArea.x : openArea.x + openArea.dx;
        int start = std::max(ptOff.x + gridDx(grid) - ctl.dx, openEnd + DpiScale(hdc, 24));
        int ctlY = rcHdr.y + rcHdr.dy - openSize.dy - kOpenDocumentYShift;
        int ctlDy = openSize.dy;
        bool stacked = false;
        if (start + ctl.dx > rc.dx - DpiScale(hdc, kInnerPadding)) {
            ctlY = rcHdr.y + rcHdr.dy + DpiScale(hdc, 6);
            // too narrow for both pairs on one row: one above the other
            if (2 * DpiScale(hdc, kInnerPadding) + ctl.dx > rc.dx) {
                stacked = true;
                ctl = MeasureThumbnailControls(hdc, fontText, true);
            }
            ctlDy = ctl.dy;
            int gridY = ctlY + ctlDy + DpiScale(hdc, 16);
            if (gridY > metrics.gridTop) {
                metrics.gridTop = gridY;
                grid = LayoutHomeGrid(metrics, nEntries);
                ptOff = Point(gridLeft(grid), metrics.gridTop);
                layoutHeader();
            }
            // from the grid's leading edge, or further back if they would not fit there
            int pad = DpiScale(hdc, kInnerPadding);
            start = std::max(pad, std::min(ptOff.x, rc.dx - pad - ctl.dx));
        }
        int ctlX = isRtl ? rc.dx - start - ctl.dx : start;
        l.thumbControls = LayoutThumbnailControls(win, hdc, fontText, ctlX, ctlY, ctlDy, isRtl, stacked);
    }
    hdr->SetBounds(rcHdr);
    openDoc->SetBounds(rcOpenDoc);
    l.rcIconOpen = rcIconOpen;
    rcOpenDoc = rcOpenDoc.Union(rcIconOpen);
    rcOpenDoc.Inflate(10, 10);
    l.openDoc = openDoc;
    auto sl = new StaticLink(rcOpenDoc, kLinkOpenFile);
    win->staticLinks.Append(sl);

    // the tiles shown, in reading order; the rest are hidden until there is room
    for (int e = 0; e < grid.shown; e++) {
        int row = e / grid.cols;
        int col = e % grid.cols;
        Rect rcTile(ptOff.x + col * (metrics.tileDx + metrics.spaceX),
                    metrics.gridTop + row * (metrics.tileDy + metrics.spaceY), metrics.tileDx, metrics.tileDy);
        if (isRtl) {
            rcTile.x = rc.dx - rcTile.x - rcTile.dx;
        }
        ThumbnailLayout& thumb = *l.thumbnails.AppendBlanks(1);
        int idx = entries[e];
        if (idx < 0) {
            thumb.placeholder = true;
            thumb.rcTile = rcTile;
            thumb.rcPage = rcTile;
            drag->areas.Append(rcTile);
            drag->paths.Append(nullptr);
            drag->copies.Append(-1);
            continue;
        }
        const HomeTileRef& tile = tiles[idx];
        LayoutTile(l, thumb, tile, rcTile, draggedIdx < 0);
        // the area under the pointer does not change with the picture shown
        Rect area = thumb.rcText.Union(rcTile.Union(thumb.rcPage));
        char* path = tile.fs->filePath;
        thumb.sl = new StaticLink(area, path, path);
        thumb.sl->copyId = thumb.copyId;
        win->staticLinks.Append(thumb.sl);
        drag->areas.Append(area);
        drag->paths.Append(path);
        drag->copies.Append(thumb.copyId);
    }

    if (draggedIdx >= 0) {
        // the dragged tile follows the pointer, in the look it would have if dropped here
        ThumbnailLayout& thumb = *l.thumbnails.AppendBlanks(1);
        Rect rcTile(drag->pt.x - drag->grab.x, drag->pt.y - drag->grab.y, metrics.tileDx, metrics.tileDy);
        LayoutTile(l, thumb, tiles[draggedIdx], rcTile, false);
        thumb.pinnedLook = drag->dropPins;
        thumb.dragged = true;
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

static void DrawTile(HDC hdc, const ThumbnailLayout& thumb, HFONT fontText, bool isRtl) {
    if (thumb.placeholder) {
        DrawTilePlaceholder(hdc, thumb.rcTile);
        return;
    }
    FileState* fs = thumb.fs;
    const Rect& page = thumb.rcPage;
    int corner = TileCornerDiameter(hdc);

    // unpinned tiles are loose cards with a shadow; pinned ones lie flat
    if (!thumb.pinnedLook) {
        DrawTileShadow(hdc, page, thumb.dragged);
    }
    GetFileStateIcon(fs);
    RenderedBitmap* thumbImg = gGlobalPrefs->saveThumbnails ? LoadThumbnail(fs) : nullptr;
    if (thumb.lastView) {
        DrawLastViewTile(hdc, page, thumb.lastView);
        RoundRect(hdc, page.x, page.y, page.x + page.dx, page.y + page.dy, corner, corner);
    } else if (!thumbImg) {
        // no picture: a plain tile with the file type's icon instead of an empty frame
        DrawFileTypeTile(hdc, page, fs->iconIdx);
    } else {
        HRGN clip = CreateRoundRectRgn(page.x, page.y, page.x + page.dx, page.y + page.dy, corner, corner);
        SelectClipRgn(hdc, clip);
        // note: we used to invert bitmaps in dark theme but that doesn't
        // make sense for thumbnails
        thumbImg->Blit(hdc, page);
        SelectClipRgn(hdc, nullptr);
        DeleteObject(clip);
        RoundRect(hdc, page.x, page.y, page.x + page.dx, page.y + page.dy, corner, corner);
    }
    if (thumb.pinnedLook) {
        DrawTilePinMark(hdc, page, isRtl);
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

static void DrawHomePageLayout(const HomePageLayout& l) {
    bool isRtl = IsUIRtl();
    auto hdc = l.hdc;
    auto win = l.win;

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
    SelectObject(hdc, penThumbBorder);
    SetTextColor(hdc, ThemeWindowTextColor());

    // the dragged tile comes last, on top
    for (const ThumbnailLayout& thumb : l.thumbnails) {
        DrawTile(hdc, thumb, fontText, isRtl);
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
