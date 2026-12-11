#include "utils/BaseUtil.h"
#include "wingui/UIModels.h"

#include "Settings.h"
#include "GlobalPrefs.h"
#include "DisplayMode.h"
#include "DocController.h"
#include "EngineBase.h"
#include "DisplayModel.h"
#include "UltraOverview.h"

#include <cmath>

bool DisplayModel::IsSpreadOverview() const {
    return overviewSavedZoom != kInvalidZoom;
}

bool DisplayModel::IsContinuousLayout() const {
    return IsSpreadOverview() || IsContinuous(displayMode);
}

bool DisplayModel::UsesOverviewBookPairing() const {
    return !IsFacing(displayMode);
}

void DisplayModel::ToggleSpreadOverview(int pageNo) {
    if (!IsSpreadOverview() && InPresentation()) {
        return;
    }
    if (!ValidPageNo(pageNo)) {
        pageNo = CurrentPageNo();
    }
    if (IsSpreadOverview()) {
        LeaveSpreadOverview(pageNo, displayMode);
        return;
    }
    overviewSavedZoom = zoomVirtual;
    overviewPage = pageNo;
    overviewColumns = 1;
    ultraPrefetchAfter = GetTickCount64() + 150;
    Relayout(kZoomFitPage, rotation);
    GoToOverviewPage(pageNo, 0, -1, false, 0);
    cb->ZoomChanged(this, zoomVirtual);
}

void DisplayModel::LeaveSpreadOverview(int pageNo, DisplayMode mode) {
    zoomVirtual = overviewSavedZoom;
    overviewSavedZoom = kInvalidZoom;
    displayMode = mode;
    viewPort.x = viewPort.y = 0;
    ultraPrefetchAfter = GetTickCount64() + 150;
    if (IsContinuous(mode) && zoomVirtual != kZoomFitContent) {
        Relayout(zoomVirtual, rotation);
    }
    GoToPage(pageNo, false);
    cb->ZoomChanged(this, zoomVirtual);
}

void DisplayModel::RelayoutOverview(float newZoomVirtual) {
    std::vector<SizeF> sizes;
    sizes.reserve(PageCount());
    for (int page = 1; page <= PageCount(); ++page) {
        sizes.push_back(PageSizeAfterRotation(page));
    }
    const ultra::OverviewGrid grid(sizes, UsesOverviewBookPairing());
    const int dpi = (int)std::lround(dpiFactor * engine->GetFileDPI());
    const Size gap(MulDiv(3 * std::max(4, pageSpacing.dx), dpi, 96),
                   MulDiv(3 * std::max(4, pageSpacing.dy), dpi, 96));
    const Size margins(windowMargin.left + windowMargin.right, windowMargin.top + windowMargin.bottom);
    const double scale = dpiFactor / 100.0;
    const double zoomMin = kZoomMin * scale;
    const double zoomMax = kZoomMax * scale;
    const bool fitWidth = newZoomVirtual == kZoomFitWidth || newZoomVirtual == kZoomFitContent;
    const bool showBars = !gGlobalPrefs->fixedPageUI.hideScrollbars;
    bool hBar = false;
    bool vBar = false;
    Size viewport;
    int columns;
    double zoom;
    for (;;) {
        viewport = Size(std::max(0, totalViewPortSize.dx - (vBar ? GetSystemMetrics(SM_CXVSCROLL) : 0)),
                        std::max(0, totalViewPortSize.dy - (hBar ? GetSystemMetrics(SM_CYHSCROLL) : 0)));
        const Size inner(std::max(0, viewport.dx - margins.dx), std::max(0, viewport.dy - margins.dy));
        if (newZoomVirtual == kZoomFitPage) {
            const auto fit = grid.FitPage(inner, gap, zoomMin, zoomMax);
            zoom = fit.zoom;
            columns = fit.columns;
        } else if (fitWidth) {
            zoom = std::clamp(grid.FitWidth(overviewColumns, inner.dx, gap.dx), zoomMin, zoomMax);
            columns = std::min(overviewColumns, grid.Columns(zoom, inner.dx, gap.dx));
        } else {
            zoom = newZoomVirtual * scale;
            columns = grid.Columns(zoom, inner.dx, gap.dx);
        }
        const Size size = grid.Measure(zoom, columns, gap);
        const bool needH = showBars && !hBar && size.dx + margins.dx > viewport.dx;
        const bool needV = showBars && !vBar && size.dy + margins.dy > viewport.dy;
        if (!needH && !needV) {
            break;
        }
        hBar |= needH;
        vBar |= needV;
    }

    const auto layout = grid.Layout(zoom, columns, gap, displayR2L);
    const int width = layout.size.dx + margins.dx;
    const int height = layout.size.dy + margins.dy;
    const int x = windowMargin.left + std::max(0, (viewport.dx - width) / 2);
    // Keep a reserved scrollbar visible if its own effect on reflow removed the overflow.
    canvasSize = Size(std::max(width, viewport.dx + (hBar ? 1 : 0)), std::max(height, viewport.dy + (vBar ? 1 : 0)));
    viewPort.SetSize(viewport);
    overviewColumns = columns;
    zoomVirtual = newZoomVirtual;
    zoomReal = (float)zoom;
    for (int page = 1; page <= PageCount(); ++page) {
        PageInfo* info = GetPageInfo(page);
        info->shown = true;
        info->pos = layout.pages[page - 1];
        info->pos.Offset(x, windowMargin.top);
        info->zoomReal = zoomReal;
    }
}

int DisplayModel::CurrentOverviewPage() const {
    if (PageVisible(overviewPage)) {
        return overviewPage;
    }
    const int first = FirstVisiblePageNo();
    return ValidPageNo(first) ? first : overviewPage;
}

void DisplayModel::RefreshOverview(bool sequential, u64 startedUs, int previousPage) {
    viewPort.x = std::clamp(viewPort.x, 0, canvasSize.dx - viewPort.dx);
    viewPort.y = std::clamp(viewPort.y, 0, canvasSize.dy - viewPort.dy);
    RecalcVisibleParts();
    overviewPage = CurrentOverviewPage();
    RenderVisibleParts(sequential, startedUs);
    cb->UpdateScrollbars(canvasSize);
    if (overviewPage != previousPage) {
        cb->PageNoChanged(this, overviewPage);
    }
    RepaintDisplay();
}

void DisplayModel::GoToOverviewPage(int pageNo, int scrollY, int scrollX, bool sequential, u64 startedUs) {
    overviewPage = pageNo;
    const Rect page = GetPageInfo(pageNo)->pos;
    if (scrollX != -1) {
        viewPort.x = scrollX;
    } else if (page.x + page.dx <= viewPort.x || page.x >= viewPort.x + viewPort.dx) {
        viewPort.x = page.x;
    }
    viewPort.y = page.y - windowMargin.top + std::max(scrollY, 0);
    RefreshOverview(sequential, startedUs);
}

bool DisplayModel::AdvanceOverviewSpread(int direction) {
    const bool book = UsesOverviewBookPairing();
    const int spread = ultra::OverviewSpreadIndex(CurrentOverviewPage(), book) + direction;
    const int first = ultra::OverviewFirstPage(spread, book);
    if (spread < 0 || !ValidPageNo(first)) {
        return false;
    }
    GoToPage(first, 0, false, -1, true);
    return true;
}

void DisplayModel::UpdateOverviewLayout(float newZoomVirtual, const Point* fixPt, Size newViewport) {
    const Point center(viewPort.dx / 2, viewPort.dy / 2);
    const bool mouseAnchor = fixPt && Rect(Point(), viewPort.Size()).Contains(*fixPt);
    const Point source = mouseAnchor ? *fixPt : center;
    int anchor = GetPageNoByPoint(source);
    if (!ValidPageNo(anchor)) {
        double closest = HUGE_VAL;
        anchor = CurrentOverviewPage();
        for (int page = 1; page <= PageCount(); ++page) {
            if (!PageVisible(page)) {
                continue;
            }
            const Rect r = GetPageInfo(page)->pageOnScreen;
            const double dx = source.x - std::clamp(source.x, r.x, r.x + r.dx);
            const double dy = source.y - std::clamp(source.y, r.y, r.y + r.dy);
            const double distance = dx * dx + dy * dy;
            if (distance < closest) {
                closest = distance;
                anchor = page;
            }
        }
    }
    const Rect oldPage = GetPageInfo(anchor)->pageOnScreen;
    const double documentX = (source.x - oldPage.x) / (double)zoomReal;
    const double documentY = (source.y - oldPage.y) / (double)zoomReal;
    totalViewPortSize = newViewport;
    Relayout(newZoomVirtual, rotation);
    const Rect newPage = GetPageInfo(anchor)->pos;
    const Point target = mouseAnchor ? source : Point(viewPort.dx / 2, viewPort.dy / 2);
    viewPort.x = newPage.x + (int)std::lround(documentX * zoomReal) - target.x;
    viewPort.y = newPage.y + (int)std::lround(documentY * zoomReal) - target.y;
    // Explicit navigation remains the anchor at Fit Page, where every page is visible.
    if (newZoomVirtual != kZoomFitPage) {
        overviewPage = anchor;
    }
    RefreshOverview(false, 0);
}
