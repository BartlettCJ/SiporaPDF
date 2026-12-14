/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "utils/BaseUtil.h"
#include "utils/Dpi.h"
#include "utils/Timer.h"
#include "utils/WinUtil.h"

#include "wingui/UIModels.h"

#include "wingui/Layout.h"
#include "wingui/FrameRateWnd.h"

#include "AppColors.h"
#include "Settings.h"
#include "DocController.h"
#include "GlobalPrefs.h"
#include "SumatraConfig.h"
#include "FileHistory.h"
#include "Annotation.h"
#include "SumatraPDF.h"
#include "MainWindow.h"
#include "resource.h"
#include "Commands.h"
#include "Canvas.h"
#include "Menu.h"
#include "HomePage.h"
#include "SiporaHomeThumbnails.h"
#include "SiporaLastView.h"
#include "SiporaHomePage.h"
#include "Translations.h"
#include "Theme.h"

static void OnPaintAbout(MainWindow* win) {
    auto t = TimeGet();
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(win->hwndCanvas, &ps);
    HDC bufDC = win->buffer->GetDC();
    win->bufferCtrl = nullptr;
    GlobalPrefs* prefs = gGlobalPrefs;
    bool hasPerms = HasPermission(Perm::SavePreferences | Perm::DiskAccess);
    // shown also while Save history is off, so that it can be turned on again there
    bool drawHome = hasPerms && prefs->showStartPage;
    if (drawHome) {
        DrawHomePage(win, bufDC);
    } else {
        DrawAboutPage(win, bufDC);
    }
    win->buffer->Flush(hdc);

    EndPaint(win->hwndCanvas, &ps);
    if (gShowFrameRate) {
        win->frameRateWnd->ShowFrameRateDur(TimeSinceInMs(t));
    }
}

static void OnMouseLeftButtonDownAbout(MainWindow* win, int x, int y, WPARAM) {
    // lf("Left button clicked on %d %d", x, y);

    // remember a link under so that on mouse up we only activate
    // link if mouse up is on the same link as mouse down
    StaticLink* link = nullptr;
    win->urlOnLastButtonDown.SetCopy(GetStaticLinkAtTemp(win->staticLinks, x, y, &link));
    // a document tile may be dragged to another place
    bool onTile = link && link->copyId >= 0;
    HomeDragButtonDown(win, x, y, onTile ? link->target : nullptr, onTile ? link->copyId : 0);
}

static bool IsLink(const char* url) {
    if (str::StartsWithI(url, "http:")) {
        return true;
    }
    if (str::StartsWithI(url, "https:")) {
        return true;
    }
    if (str::StartsWithI(url, "mailto:")) {
        return true;
    }
    return false;
}

// The document whose tiles show their last-view pictures while the pointer is
// over one of them; nullptr for none.
static void SetHomeHover(MainWindow* win, const char* path) {
    const char* prev = win->homeHoverPath.Get();
    if ((!prev && !path) || (prev && path && str::EqI(prev, path))) {
        return;
    }
    // redraw only if the tiles change
    FileState* prevFs = prev ? gFileHistory.FindByPath(prev) : nullptr;
    FileState* fs = path ? gFileHistory.FindByPath(path) : nullptr;
    bool redraw = (prevFs && HasLastViewPicture(prevFs)) || (fs && HasLastViewPicture(fs));
    win->homeHoverPath.SetCopy(path);
    if (redraw) {
        InvalidateRect(win->hwndCanvas, nullptr, FALSE);
        UpdateWindow(win->hwndCanvas);
    }
}

static void OnMouseMoveAbout(MainWindow* win, int x, int y, WPARAM wp) {
    if (HomeDragMouseMove(win, x, y, (wp & MK_LBUTTON) != 0)) {
        return;
    }
    StaticLink* link = nullptr;
    const char* path = nullptr;
    if (GetStaticLinkAtTemp(win->staticLinks, x, y, &link) && link->copyId >= 0) {
        path = link->target;
        TRACKMOUSEEVENT tme{};
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = win->hwndCanvas;
        TrackMouseEvent(&tme);
    }
    SetHomeHover(win, path);
}

static void OnMouseLeftButtonUpAbout(MainWindow* win, int x, int y, WPARAM) {
    if (HomeDragButtonUp(win, x, y)) {
        win->urlOnLastButtonDown.Set(nullptr);
        return;
    }
    StaticLink* link = nullptr;
    char* url = GetStaticLinkAtTemp(win->staticLinks, x, y, &link);
    char* prevUrl = win->urlOnLastButtonDown;
    bool clickedURL = url && str::Eq(url, prevUrl);
    win->urlOnLastButtonDown.Set(nullptr);
    if (!clickedURL) {
        return;
    }
    if (OpenLocalAboutLink(url)) {
        return;
    }
    if (str::Eq(url, kLinkOpenFile)) {
        HwndSendCommand(win->hwndFrame, CmdOpenFile);
    } else if (str::Eq(url, kLinkHideList)) {
        gGlobalPrefs->showStartPage = false;
        win->RedrawAll(true);
    } else if (str::Eq(url, kLinkShowList)) {
        gGlobalPrefs->showStartPage = true;
        win->RedrawAll(true);
    } else if (str::Eq(url, kLinkSaveThumbnails)) {
        ToggleSaveThumbnails();
    } else if (str::Eq(url, kLinkClearThumbnails)) {
        OnClearThumbnails(win);
    } else if (str::Eq(url, kLinkSaveHistory)) {
        OnToggleSaveHistory(win);
    } else if (str::Eq(url, kLinkClearHistory)) {
        OnClearHistory(win);
    } else if (IsLink(url)) {
        SumatraLaunchBrowser(url);
    } else {
        // assume it's a thumbnail of a document
        auto path = url;
        ReportIf(!path);
        // read before ending the hover: its redraw rebuilds win->staticLinks, which frees link
        int copyId = (link && link->copyId >= 0) ? link->copyId : 0;
        SetHomeHover(win, nullptr);
        // ctrl forces always opening
        OpenDocumentTile(win, path, copyId, false, IsCtrlPressed(), true);
    }
    // HwndSetFocus(win->hwndFrame);
}

static void OnMouseRightButtonDownAbout(MainWindow* win, int x, int y, WPARAM) {
    // lf("Right button clicked on %d %d", x, y);
    HwndSetFocus(win->hwndFrame);
    win->dragStart = Point(x, y);
}

static void OnMouseRightButtonUpAbout(MainWindow* win, int x, int y, WPARAM) {
    int isDrag = IsDragDistance(x, win->dragStart.x, y, win->dragStart.y);
    if (isDrag) {
        return;
    }
    OnAboutContextMenu(win, x, y);
}

static LRESULT OnSetCursorAbout(MainWindow* win, HWND hwnd) {
    if (IsHomeTileDragging(win)) {
        SetCursorCached(IDC_SIZEALL);
        return TRUE;
    }
    Point pt = HwndGetCursorPos(hwnd);
    if (!pt.IsEmpty()) {
        StaticLink* link;
        if (GetStaticLinkAtTemp(win->staticLinks, pt.x, pt.y, &link)) {
            win->ShowToolTip(link->tooltip, link->rect);
            SetCursorCached(IDC_HAND);
        } else {
            win->DeleteToolTip();
            SetCursorCached(IDC_ARROW);
        }
        return TRUE;
    }

    win->DeleteToolTip();
    return FALSE;
}

LRESULT WndProcCanvasAbout(MainWindow* win, HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    int x = GET_X_LPARAM(lp);
    int y = GET_Y_LPARAM(lp);
    switch (msg) {
        case WM_LBUTTONDOWN:
            OnMouseLeftButtonDownAbout(win, x, y, wp);
            return 0;

        case WM_LBUTTONUP:
            OnMouseLeftButtonUpAbout(win, x, y, wp);
            return 0;

        case WM_LBUTTONDBLCLK:
            OnMouseLeftButtonDownAbout(win, x, y, wp);
            return 0;

        case WM_RBUTTONDOWN:
            OnMouseRightButtonDownAbout(win, x, y, wp);
            return 0;

        case WM_RBUTTONUP:
            OnMouseRightButtonUpAbout(win, x, y, wp);
            return 0;

        case WM_SETCURSOR:
            if (OnSetCursorAbout(win, hwnd)) {
                return TRUE;
            }
            return DefWindowProc(hwnd, msg, wp, lp);

        case WM_CONTEXTMENU:
            OnAboutContextMenu(win, 0, 0);
            return 0;

        case WM_MOUSEMOVE:
            OnMouseMoveAbout(win, x, y, wp);
            return 0;

        case WM_MOUSELEAVE:
            SetHomeHover(win, nullptr);
            return 0;

        case WM_CAPTURECHANGED:
            // another window took the mouse during a drag
            if ((HWND)lp != hwnd) {
                CancelHomeTileDrag(win);
            }
            return 0;

        case WM_PAINT:
            OnPaintAbout(win);
            return 0;

        default:
            return DefWindowProc(hwnd, msg, wp, lp);
    }
}
