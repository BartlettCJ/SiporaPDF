/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "utils/BaseUtil.h"
#include "utils/ScopedWin.h"
#include "utils/WinUtil.h"
#include "utils/Timer.h"

#include "wingui/UIModels.h"

#include "Settings.h"
#include "DocController.h"
#include "EngineBase.h"
#include "EngineAll.h"
#include "DisplayModel.h"
#include "GlobalPrefs.h"
#include "RenderCache.h"
#include "UltraRetention.h"
#include "TextSelection.h"

#include "utils/Log.h"

#pragma warning(disable : 28159) // silence /analyze: Consider using 'GetTickCount64' instead of 'GetTickCount'

// TODO: remove this and always conserve memory?
/* Define if you want to conserve memory by always freeing cached bitmaps
   for pages not visible. Disabling this might lead to pages not rendering
   due to insufficient (GDI) memory. */
#define CONSERVE_MEMORY

#if defined(CONSERVE_MEMORY)
bool gConserveMemory = true;
#else
bool gConserveMemory = false;
#endif

static DWORD WINAPI RenderCacheThread(LPVOID data);

bool gShowTileLayout = false;

RenderCache::RenderCache() : maxTileSize({GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)}) {
    // enable when debugging RenderCache logic
    // gEnableDbgLog = true;

    isRemoteSession = GetSystemMetrics(SM_REMOTESESSION);
    textColor = WIN_COL_BLACK;
    backgroundColor = WIN_COL_WHITE;

    InitializeCriticalSection(&cacheAccess);
    InitializeCriticalSection(&requestAccess);

    startRendering = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    renderThread = CreateThread(nullptr, 0, RenderCacheThread, this, 0, nullptr);
    ReportIf(nullptr == renderThread);
}

RenderCache::~RenderCache() {
    EnterCriticalSection(&requestAccess);
    EnterCriticalSection(&cacheAccess);

    // wait for shutdown
    AtomicBoolSet(&shouldExit, true);
    // wake the thread in case it's waiting on startRendering event
    SetEvent(startRendering);
    DWORD res = WaitForSingleObject(renderThread, 5000);
    if (res == WAIT_TIMEOUT) {
        logf("RenderCache::WaitForShutdown: thread didn't exit in 5 seconds\n");
    }

    CloseHandle(renderThread);
    CloseHandle(startRendering);
    if (curReq || 0 != requestCount || cacheCount != 0) {
        logvf("RenderCache::~RenderCache: curReq: 0x%p, requestCount: %d, cacheCount: %d\n", curReq, requestCount,
              cacheCount);
        ReportIf(true);
    }

    LeaveCriticalSection(&cacheAccess);
    DeleteCriticalSection(&cacheAccess);
    LeaveCriticalSection(&requestAccess);
    DeleteCriticalSection(&requestAccess);
}

/* Find a bitmap for a page defined by <dm> and <pageNo> and optionally also
   <rotation> and <zoom> in the cache - call DropCacheEntry when you
   no longer need a found entry. */
BitmapCacheEntry* RenderCache::Find(DisplayModel* dm, int pageNo, int rotation, float zoom, TilePosition* tile) {
    ScopedCritSec scope(&cacheAccess);
    rotation = NormalizeRotation(rotation);
    for (int i = 0; i < cacheCount; i++) {
        BitmapCacheEntry* e = cache[i];
        if ((dm == e->dm) && (pageNo == e->pageNo) && (rotation == e->rotation) &&
            (kInvalidZoom == zoom || zoom == e->zoom) && (!tile || e->tile == *tile)) {
            e->refs++;
            ReportIf(i != e->cacheIdx);
            return e;
        }
    }
    return nullptr;
}

bool RenderCache::Exists(DisplayModel* dm, int pageNo, int rotation, float zoom, TilePosition* tile) {
    BitmapCacheEntry* entry = Find(dm, pageNo, rotation, zoom, tile);
    if (entry) {
        DropCacheEntry(entry);
    }
    return entry != nullptr;
}

bool RenderCache::DropCacheEntry(BitmapCacheEntry* entry, UltraReason reason) {
    ScopedCritSec scope(&cacheAccess);
    ReportIf(!entry);
    if (!entry) {
        return false;
    }
    int idx = entry->cacheIdx;
    ReportIf(idx < 0);
    ReportIf(idx >= cacheCount);
    if ((idx < 0) || (idx >= cacheCount)) {
        return false;
    }
    ReportIf(entry->refs <= 0);
    --entry->refs;
    if (entry->refs > 0) {
        return false;
    }
    ReportIf(entry->refs != 0);
    ReportIf(cache[idx] != entry);
    logvf("RenderCache::DropCacheEntry: dm: 0x%p, pageNo: %d, rotation: %d, zoom: %.2f\n", entry->dm, entry->pageNo,
          entry->rotation, entry->zoom);

    cacheBytes -= entry->bytes;
    UltraTrace(UltraEvent::CacheDrop, entry->dm->ultraDocId, 0, entry->traceRequest, entry->pageNo,
               (i64)reason, entry->bytes, cacheBytes, cacheCount - 1, entry->tile.res);
    delete entry;

    // fast removal by replacing freed item with the item at the end
    cache[idx] = nullptr;
    int lastIdx = cacheCount - 1;
    if ((lastIdx >= 0) && (idx != lastIdx)) {
        cache[idx] = cache[lastIdx];
        cache[idx]->cacheIdx = idx;
        cache[lastIdx] = nullptr;
    }
    cacheCount--;
    ReportIf(cacheCount < 0);

    // LogCacheSize();
    return true;
}

static bool FreeIfFull(RenderCache* rc, const PageRenderRequest& req) {
    int n = rc->cacheCount;
    if (n < kStandardBitmapLimit) {
        return true;
    }

    DisplayModel* dm = req.dm;
    // free an invisible page of the same DisplayModel ...
    for (int i = 0; i < n; i++) {
        auto entry = rc->cache[i];
        if (entry->dm == dm && !dm->PageVisibleNearby(entry->pageNo)) {
            bool didDrop = rc->DropCacheEntry(entry, UltraReason::Capacity);
            if (didDrop) {
                return true;
            }
        }
    }

    // ... or just the oldest cached page
    for (int i = 0; i < n; i++) {
        auto entry = rc->cache[i];
        if (entry->dm == dm) {
            // don't free pages from the document we're currently displaying
            // as it leads to flicker
            // TODO: it can still flicker if the dm is from a visible tab
            // in a different window, but it's harder to detect
            continue;
        }
        bool didDrop = rc->DropCacheEntry(entry, UltraReason::Capacity);
        if (didDrop) {
            return true;
        }
    }
    return false;
}

// Called with cacheAccess held. Borrowed bitmaps stay charged and cannot be evicted.
bool RenderCache::EvictColdBitmap(UltraReason reason) {
    BitmapCacheEntry* victim = nullptr;
    UltraBitmapRank victimRank{};
    for (int i = 0; i < cacheCount; ++i) {
        auto entry = cache[i];
        DisplayModel* dm = entry->dm;
        const bool selected = cacheViewStamp && dm->ultraCacheViewStamp == cacheViewStamp;
        const int first = dm->ultraCacheFirst;
        const int last = dm->ultraCacheLast;
        const bool onScreen = selected && dm->ultraCacheExposed && entry->pageNo >= first && entry->pageNo <= last;
        if (entry->refs != 1 || (onScreen && !entry->outOfDate)) {
            continue;
        }
        const auto rank = UltraRankBitmap(selected, dm == primaryView, dm->ultraCacheLastSelected, first, last,
                                          entry->pageNo, entry->outOfDate, entry->lastPaint);
        if (!victim || rank < victimRank) {
            victim = entry;
            victimRank = rank;
        }
    }
    return victim && DropCacheEntry(victim, reason);
}

static u64 BitmapBytes(RenderedBitmap* bmp) {
    BITMAP bm{};
    if (bmp && bmp->GetBitmap() && GetObjectW(bmp->GetBitmap(), sizeof(bm), &bm) == sizeof(bm)) {
        return (u64)bm.bmWidthBytes * bm.bmHeight;
    }
    if (!bmp) {
        return 0;
    }
    auto size = bmp->GetSize();
    return (u64)std::max(0, size.dx) * std::max(0, size.dy) * 4;
}

void RenderCache::Add(PageRenderRequest& req, RenderedBitmap* bmp) {
    ScopedCritSec scope(&cacheAccess);
    req.rotation = NormalizeRotation(req.rotation);
    const u64 bytes = BitmapBytes(bmp);

    // Replace a previous raster for this tile. Reload and color invalidation
    // use the same upstream cache key and lifetime synchronization.
    FreePage(req.dm, req.pageNo, &req.tile);

    if (ultraMode) {
        if (!req.speculative) {
            while ((cacheCount == kUltraBitmapLimit || (cacheLimit && cacheBytes + bytes > cacheLimit)) &&
                   EvictColdBitmap()) {
            }
        }
        if (cacheCount == kUltraBitmapLimit || (req.speculative && cacheLimit && cacheBytes + bytes > cacheLimit)) {
            UltraTrace(UltraEvent::CacheStore, req.dm->ultraDocId, req.viewId, req.traceId, req.pageNo, 0, cacheBytes,
                       cacheCount, req.speculative, (i64)UltraReason::Capacity);
            delete bmp;
            return;
        }
    } else if (!FreeIfFull(this, req)) {
        UltraTrace(UltraEvent::CacheStore, req.dm->ultraDocId, req.viewId, req.traceId, req.pageNo, 0, cacheBytes,
                   cacheCount, req.speculative, (i64)UltraReason::Capacity);
        delete bmp;
        return;
    }

    auto entry = new BitmapCacheEntry(req.dm, req.pageNo, req.rotation, req.zoom, req.tile, bmp);
    entry->bytes = bytes;
    entry->lastPaint = req.speculative ? 0 : GetTickCount64();
    entry->traceRequest = req.traceId;
    entry->prefetched = req.speculative;
    entry->cacheIdx = cacheCount;
    cache[cacheCount++] = entry;
    cacheBytes += bytes;
    UltraTrace(UltraEvent::CacheStore, req.dm->ultraDocId, req.viewId, req.traceId, req.pageNo, bytes, cacheBytes,
               cacheCount, req.speculative, (i64)(bmp && bmp->IsValid() ? UltraReason::Ready : UltraReason::RenderFailed),
               req.tile.res);
}

static RectF GetTileRect(RectF pagerect, TilePosition tile) {
    ReportIf(tile.res > 30);
    RectF rect;
    rect.dx = pagerect.dx / (1ULL << tile.res);
    rect.dy = pagerect.dy / (1ULL << tile.res);
    rect.x = pagerect.x + tile.col * rect.dx;
    rect.y = pagerect.y + ((1ULL << tile.res) - tile.row - 1) * rect.dy;
    return rect;
}

// get the coordinates of a specific tile
static Rect GetTileRectDevice(EngineBase* engine, int pageNo, int rotation, float zoom, TilePosition tile) {
    RectF mediabox = engine->PageMediabox(pageNo);
    if (tile.res > 0 && tile.res != INVALID_TILE_RES) {
        mediabox = GetTileRect(mediabox, tile);
    }
    RectF pixelbox = engine->Transform(mediabox, pageNo, zoom, rotation);
    return pixelbox.Round();
}

static RectF GetTileRectUser(EngineBase* engine, int pageNo, int rotation, float zoom, TilePosition tile) {
    Rect pixelbox = GetTileRectDevice(engine, pageNo, rotation, zoom, tile);
    return engine->Transform(ToRectF(pixelbox), pageNo, zoom, rotation, true);
}

static Rect GetTileOnScreen(EngineBase* engine, int pageNo, int rotation, float zoom, TilePosition tile,
                            Rect pageOnScreen) {
    Rect bbox = GetTileRectDevice(engine, pageNo, rotation, zoom, tile);
    bbox.Offset(pageOnScreen.x, pageOnScreen.y);
    return bbox;
}

static bool IsTileVisible(DisplayModel* dm, int pageNo, TilePosition tile, float fuzz = 0) {
    if (!dm) {
        return false;
    }
    PageInfo* pageInfo = dm->GetPageInfo(pageNo);
    EngineBase* engine = dm->GetEngine();
    if (!engine || !pageInfo) {
        return false;
    }
    int rotation = dm->GetRotation();
    float zoom = dm->GetZoomReal(pageNo);
    Rect r = pageInfo->pageOnScreen;
    Rect tileOnScreen = GetTileOnScreen(engine, pageNo, rotation, zoom, tile, r);
    // consider nearby tiles visible depending on the fuzz factor
    tileOnScreen.x -= (int)(tileOnScreen.dx * fuzz * 0.5);
    tileOnScreen.dx = (int)(tileOnScreen.dx * (fuzz + 1));
    tileOnScreen.y -= (int)(tileOnScreen.dy * fuzz * 0.5);
    tileOnScreen.dy = (int)(tileOnScreen.dy * (fuzz + 1));
    Rect screen(Point(), dm->GetViewPort().Size());
    return !tileOnScreen.Intersect(screen).IsEmpty();
}

/* Free all bitmaps in the cache that are of a specific page (or all pages
   of the given DisplayModel, or even all invisible pages). */
void RenderCache::FreePage(DisplayModel* dm, int pageNo, TilePosition* tile) {
    logvf("RenderCache::FreePage: dm: 0x%p, pageNo: %d\n", dm, pageNo);
    ReportIf(!dm || (pageNo == kInvalidPageNo));
    if (!dm || (pageNo == kInvalidPageNo)) {
        return;
    }
    ScopedCritSec scope(&cacheAccess);

    // must go from end becaues freeing changes the cache
    for (int i = cacheCount - 1; i >= 0; i--) {
        BitmapCacheEntry* entry = cache[i];
        bool shouldFree = (entry->dm == dm) && (entry->pageNo == pageNo);
        if (shouldFree && tile) {
            // a given tile of the page or all tiles not rendered at a given resolution
            // (and at resolution 0 for quick zoom previews)
            shouldFree = (entry->tile == *tile ||
                          tile->row == (USHORT)-1 && entry->tile.res > 0 && entry->tile.res != tile->res ||
                          tile->row == (USHORT)-1 && entry->tile.res == 0 && entry->outOfDate);
        }
        if (shouldFree) {
            DropCacheEntry(entry);
        }
    }
}

void RenderCache::FreeForDisplayModel(DisplayModel* dm) {
    logvf("RenderCache::FreeForDisplayModel: dm: 0x%p\n", dm);
    ScopedCritSec scope(&cacheAccess);
    if (primaryView == dm) {
        primaryView = nullptr;
    }
    // must go from end becaues freeing changes the cache
    for (int i = cacheCount - 1; i >= 0; i--) {
        BitmapCacheEntry* entry = cache[i];
        if (entry->dm == dm) {
            DropCacheEntry(entry);
        }
    }
}

void RenderCache::FreeNotVisible() {
    // logvf("RenderCache::FreeNotVisible\n");
    ScopedCritSec scope(&cacheAccess);
    // must go from end becaues freeing changes the cache
    for (int i = cacheCount - 1; i >= 0; i--) {
        BitmapCacheEntry* entry = cache[i];
        // all invisible pages resp. page tiles
        bool shouldFree = !entry->dm->PageVisibleNearby(entry->pageNo);
        if (!shouldFree && entry->tile.res > 1) {
            shouldFree = !IsTileVisible(entry->dm, entry->pageNo, entry->tile, 2.0);
        }
        if (shouldFree) {
            DropCacheEntry(entry);
        }
    }
}

// keep the cached bitmaps for visible pages to avoid flickering during a reload.
// mark invisible pages as out-of-date to prevent inconsistencies
void RenderCache::KeepForDisplayModel(DisplayModel* oldDm, DisplayModel* newDm) {
    if (gGlobalPrefs->ultraCacheEnabled || gGlobalPrefs->ultraMissedPageWarning) {
        FreeForDisplayModel(oldDm);
        return;
    }
    ScopedCritSec scope(&cacheAccess);
    for (int i = 0; i < cacheCount; i++) {
        BitmapCacheEntry* entry = cache[i];
        if (entry->dm != oldDm) {
            continue;
        }
        if (oldDm->PageVisible(entry->pageNo)) {
            entry->dm = newDm;
        }
        // make sure that the page is rerendered eventually
        entry->zoom = kInvalidZoom;
        entry->outOfDate = true;
    }
}

// marks all tiles containing rect of pageNo as out of date
void RenderCache::Invalidate(DisplayModel* dm, int pageNo, RectF rect) {
    ScopedCritSec scopeReq(&requestAccess);

    ClearQueueForDisplayModel(dm, pageNo);
    if (curReq && curReq->dm == dm && curReq->pageNo == pageNo) {
        AbortCurrentRequest();
    }

    ScopedCritSec scopeCache(&cacheAccess);

    RectF mediabox = dm->GetEngine()->PageMediabox(pageNo);
    for (int i = 0; i < cacheCount; i++) {
        auto e = cache[i];
        if (e->dm == dm && e->pageNo == pageNo && !GetTileRect(mediabox, e->tile).Intersect(rect).IsEmpty()) {
            e->zoom = kInvalidZoom;
            e->outOfDate = true;
        }
    }
}

// determine the count of tiles required for a page at a given zoom level
USHORT RenderCache::GetTileRes(DisplayModel* dm, int pageNo) const {
    return GetTileRes(dm, pageNo, dm->GetZoomReal(pageNo));
}

USHORT RenderCache::GetTileRes(DisplayModel* dm, int pageNo, float zoom) const {
    auto engine = dm->GetEngine();
    RectF mediabox = engine->PageMediabox(pageNo);
    float zoomVirt = dm->GetZoomVirtual();
    Rect viewPort = dm->GetViewPort();
    int rotation = dm->GetRotation();
    RectF pixelbox = engine->Transform(mediabox, pageNo, zoom, rotation);

    float factorW = (float)pixelbox.dx / (maxTileSize.dx + 1);
    float factorH = (float)pixelbox.dy / (maxTileSize.dy + 1);
    // using the geometric mean instead of the maximum factor
    // so that the tile area doesn't get too small in comparison
    // to maxTileSize (but remains smaller)
    float factorAvg = sqrtf(factorW * factorH);

    // use larger tiles when fitting page or width or when a page is smaller
    // than the visible canvas width/height or when rendering pages
    // without clipping optimizations
    if (zoomVirt == kZoomFitPage || zoomVirt == kZoomFitWidth || pixelbox.dx <= viewPort.dx ||
        pixelbox.dy < viewPort.dy || !engine->HasClipOptimizations(pageNo)) {
        factorAvg /= 2.0;
    }

    USHORT res = 0;
    if (factorAvg > 1.5) {
        res = (USHORT)ceilf(log(factorAvg) / log(2.0f));
    }
    // limit res to 30, so that (1 << res) doesn't overflow for 32-bit signed int
    return std::min(res, (USHORT)30);
}

// get the maximum resolution available for the given page
USHORT RenderCache::GetMaxTileRes(DisplayModel* dm, int pageNo, int rotation) {
    ScopedCritSec scope(&cacheAccess);
    USHORT maxRes = 0;
    for (int i = 0; i < cacheCount; i++) {
        auto e = cache[i];
        if (e->dm == dm && e->pageNo == pageNo && e->rotation == rotation) {
            maxRes = std::max(e->tile.res, maxRes);
        }
    }
    return maxRes;
}

// reduce the size of tiles in order to hopefully use less memory overall
bool RenderCache::ReduceTileSize() {
    logvf("RenderCache::ReduceTileSize: reducing tile size (current: %d x %d)\n", maxTileSize.dx, maxTileSize.dy);
    if (maxTileSize.dx < 200 || maxTileSize.dy < 200) {
        return false;
    }

    ScopedCritSec scope1(&requestAccess);
    ScopedCritSec scope2(&cacheAccess);

    if (maxTileSize.dx > maxTileSize.dy) {
        maxTileSize.dx /= 2;
    } else {
        maxTileSize.dy /= 2;
    }

    // invalidate all rendered bitmaps and all requests
    while (cacheCount > 0) {
        FreeForDisplayModel(cache[0]->dm);
    }
    while (requestCount > 0) {
        ClearQueueForDisplayModel(requests[0].dm);
    }
    AbortCurrentRequest();

    return true;
}

constexpr u64 kMiB = 1024ull * 1024ull;

static u64 MemoryReserve(const MEMORYSTATUSEX& memory) {
    const u64 configured = (u64)std::clamp(gGlobalPrefs->ultraReserveMiB, 0, 262144) * kMiB;
    const u64 automatic = std::max(2048 * kMiB, memory.ullTotalPhys / 8);
    return std::min(configured ? configured : automatic, memory.ullTotalPhys / 3);
}

void RenderCache::MaintainUltraCache(DisplayModel* dm, const UltraCacheView* views, size_t count, u64 standDownAt) {
    const u64 now = GetTickCount64();
    if (now - lastMaintenance < 1000) {
        return;
    }
    lastMaintenance = now;
    ScopedCritSec requestLock(&requestAccess);
    ScopedCritSec cacheLock(&cacheAccess);
    const u64 previousStamp = cacheViewStamp++;
    for (size_t i = 0; i < count; ++i) {
        const auto& view = views[i];
        DisplayModel* selected = view.dm;
        if (!selected->ultraCacheLastSelected || selected->ultraCacheViewStamp != previousStamp ||
            (selected == dm && selected != primaryView)) {
            selected->ultraCacheLastSelected = now;
        }
        selected->ultraCacheViewStamp = cacheViewStamp;
        selected->ultraCacheExposed = view.exposed;
        selected->ultraCacheFirst = view.first;
        selected->ultraCacheLast = view.last;
    }
    primaryView = dm;
    ultraMode = gGlobalPrefs->ultraCacheEnabled && sizeof(void*) == 8;
    if (!ultraMode) {
        while (cacheCount > kStandardBitmapLimit && EvictColdBitmap()) {
        }
        return;
    }

    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (!GlobalMemoryStatusEx(&memory)) {
        pressureUntil = now + 5000;
        if (dm) {
            dm->RecordUltraPrefetch(UltraReason::MemoryUnavailable);
        }
        return;
    }

    const u64 configured = (u64)std::clamp(gGlobalPrefs->ultraCacheMiB, 0, 262144) * kMiB;
    cacheLimit = configured ? configured : std::min(12288 * kMiB, memory.ullTotalPhys / 8);
    const u64 reserve = MemoryReserve(memory);
    const u64 commitReserve = std::min(1024 * kMiB, reserve);
    const u64 shortfall = std::max(reserve > memory.ullAvailPhys ? reserve - memory.ullAvailPhys : 0,
                                   commitReserve > memory.ullAvailPageFile ? commitReserve - memory.ullAvailPageFile : 0);
    const DWORD gdiObjects = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    const bool gdiPressure = gdiObjects >= 7000;
    UltraReason trimReason = UltraReason::Capacity;
    u64 target = cacheLimit;
    if (shortfall || gdiPressure) {
        trimReason = UltraReason::PressureTrim;
        pressureUntil = now + 5000;
        const u64 release = std::max(shortfall, 128 * kMiB);
        target = cacheBytes > release ? std::min(target, cacheBytes - release) : 0;
    }

    const bool standingDown = standDownAt && now >= standDownAt;
    if (standingDown) {
        if (trimReason == UltraReason::Capacity) {
            trimReason = UltraReason::IdleTrim;
        }
        if (idleTrimStart != standDownAt) {
            idleTrimStart = standDownAt;
            idleBaselineBytes = cacheBytes;
        }
        constexpr u64 timeMs[] = {0, 120000, 420000, 1020000, 1620000};
        constexpr u64 retainPermille[] = {1000, 500, 250, 125, 0};
        const u64 elapsed = now - standDownAt;
        u64 retain = 0;
        for (size_t i = 1; i < dimof(timeMs); ++i) {
            if (elapsed < timeMs[i]) {
                retain = retainPermille[i - 1] - (retainPermille[i - 1] - retainPermille[i]) *
                         (elapsed - timeMs[i - 1]) / (timeMs[i] - timeMs[i - 1]);
                break;
            }
        }
        target = std::min(target, idleBaselineBytes * retain / 1000);
    } else {
        idleTrimStart = 0;
    }

    const bool pausePrefetch = !dm || now < pressureUntil || standingDown;
    const auto stopReason = now < pressureUntil ? UltraReason::Pressure :
                            standingDown ? UltraReason::Idle : UltraReason::Inactive;
    int next = 0;
    for (int i = 0; i < requestCount; ++i) {
        auto& queued = requests[i];
        if (queued.speculative && (pausePrefetch || queued.dm != dm)) {
            UltraTrace(UltraEvent::QueueDrop, queued.dm->ultraDocId, queued.viewId, queued.traceId, queued.pageNo,
                       (i64)stopReason, 1);
        } else {
            requests[next++] = queued;
        }
    }
    requestCount = next;
    if (curReq && curReq->speculative && (pausePrefetch || curReq->dm != dm)) {
        DisplayModel* pending = curReq->dm;
        const bool exposed = pending->ultraCacheViewStamp == cacheViewStamp && pending->ultraCacheExposed;
        if (!exposed || curReq->pageNo < pending->ultraCacheFirst || curReq->pageNo > pending->ultraCacheLast) {
            AbortCurrentRequest();
        }
    }
    for (int i = 0; i < 32 && cacheBytes > target && EvictColdBitmap(trimReason); ++i) {
    }
    UltraTrace(UltraEvent::CacheState, dm ? dm->ultraDocId : 0, dm ? dm->ultraViewId : 0, 0, 0, cacheBytes, target,
               cacheCount, memory.ullAvailPhys, memory.ullAvailPageFile, gdiObjects);
}

UltraCacheStatus RenderCache::GetUltraCacheStatus(DisplayModel* dm) {
    UltraCacheStatus status;
    const int rotation = NormalizeRotation(dm->GetRotation());
    {
        ScopedCritSec lock(&requestAccess);
        const auto addPending = [&](const PageRenderRequest& req) {
            if (req.dm == dm && req.rotation == rotation && !req.abort) {
                status.pendingPages.push_back(req.pageNo);
                status.warming |= req.speculative;
            }
        };
        if (curReq) {
            addPending(*curReq);
        }
        for (int i = 0; i < requestCount; ++i) {
            addPending(requests[i]);
        }
    }
    std::sort(status.pendingPages.begin(), status.pendingPages.end());

    struct CachedTile {
        int page;
        float zoom;
        USHORT res;
    };
    Vec<CachedTile> tiles;
    {
        ScopedCritSec lock(&cacheAccess);
        for (int i = 0; i < cacheCount; ++i) {
            auto* entry = cache[i];
            if (entry->dm == dm && entry->rotation == rotation && !entry->outOfDate && entry->bitmap &&
                entry->bitmap->IsValid()) {
                tiles.Append({entry->pageNo, entry->zoom, entry->tile.res});
            }
        }
    }
    if (tiles.empty()) {
        return status;
    }
    // Resolve the current zoom and tile layout once per page, outside the cache lock.
    // Add() maintains one entry for each tile position.
    std::sort(tiles.begin(), tiles.end(), [](const CachedTile& a, const CachedTile& b) { return a.page < b.page; });
    for (size_t first = 0, end = 0; first < tiles.size(); first = end) {
        const int page = tiles[first].page;
        const float zoom = dm->GetZoomReal(page, true);
        const USHORT res = zoom == kInvalidZoom ? INVALID_TILE_RES : GetTileRes(dm, page, zoom);
        int matching = 0;
        for (end = first; end < tiles.size() && tiles[end].page == page; ++end) {
            matching += tiles[end].zoom == zoom && tiles[end].res == res;
        }
        if (res <= 6 && matching == (1 << (2 * res))) {
            status.readyPages.push_back(page);
        } else if (matching > 0) {
            status.partialPages.push_back(page);
        }
    }
    return status;
}

bool RenderCache::PrefetchSpread(DisplayModel* dm, int first, int last) {
    if (!cacheLimit || GetTickCount64() < pressureUntil || dm->pauseRendering) {
        dm->RecordUltraPrefetch(!cacheLimit ? UltraReason::MemoryUnavailable : dm->pauseRendering ?
                                                                                   UltraReason::Inactive :
                                                                                   UltraReason::Pressure, first);
        return false;
    }
    ScopedCritSec requestLock(&requestAccess);
    if (requestCount || curReq) {
        dm->RecordUltraPrefetch(UltraReason::Busy, first, requestCount);
        return false;
    }
    ScopedCritSec cacheLock(&cacheAccess);

    struct Prospect {
        int page;
        float zoom;
        TilePosition tile;
    };
    Prospect work[MAX_PAGE_REQUESTS];
    int count = 0;
    u64 estimate = 0;
    const int rotation = NormalizeRotation(dm->GetRotation());
    for (int page = first; page <= last; ++page) {
        const USHORT res = GetTileRes(dm, page);
        if (res > 1) {
            dm->RecordUltraPrefetch(UltraReason::HighZoom, page, res);
            // At very high zoom, only demand-render the visible tiles.
            return true;
        }
        const float zoom = dm->GetZoomReal(page);
        for (USHORT row = 0; row < (1 << res); ++row) {
            for (USHORT col = 0; col < (1 << res); ++col) {
                TilePosition tile(res, row, col);
                if (Exists(dm, page, rotation, zoom, &tile)) {
                    continue;
                }
                Rect pixels = GetTileRectDevice(dm->GetEngine(), page, rotation, zoom, tile);
                if (pixels.dx <= 0 || pixels.dy <= 0 || pixels.dx > 16000 || pixels.dy > 16000) {
                    dm->RecordUltraPrefetch(UltraReason::InvalidSize, page);
                    return true;
                }
                // Reserve conservatively for both the cached DIB and temporary raster.
                estimate += (u64)(pixels.dx + 2) * (pixels.dy + 2) * 4;
                ReportIf(count >= dimof(work));
                if (count == dimof(work)) {
                    return true;
                }
                work[count++] = {page, zoom, tile};
            }
        }
    }
    if (!count) {
        return true;
    }

    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (cacheBytes + estimate > cacheLimit || cacheCount + count > kUltraBitmapLimit) {
        dm->RecordUltraPrefetch(UltraReason::BitmapBudget, first, estimate);
        return false;
    }
    if (GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) + count >= 7000) {
        dm->RecordUltraPrefetch(UltraReason::HandleBudget, first);
        return false;
    }
    if (!GlobalMemoryStatusEx(&memory)) {
        dm->RecordUltraPrefetch(UltraReason::MemoryUnavailable, first);
        return false;
    }
    const u64 reserve = MemoryReserve(memory);
    if (memory.ullAvailPhys < reserve + estimate * 2 ||
        memory.ullAvailPageFile < std::min(1024 * kMiB, reserve) + estimate * 2) {
        pressureUntil = GetTickCount64() + 5000;
        dm->RecordUltraPrefetch(UltraReason::Pressure, first, estimate);
        return false;
    }
    dm->RecordUltraPrefetch(UltraReason::Ready, first, count);
    UltraTrace(UltraEvent::PrefetchBatch, dm->ultraDocId, dm->ultraViewId, 0, first, last, count, estimate, cacheBytes,
               cacheLimit, dm->ultraDirection);
    for (int i = count - 1; i >= 0; --i) {
        auto& item = work[i];
        Render(dm, item.page, rotation, item.zoom, &item.tile, nullptr, nullptr, true);
    }
    return false; // Recheck this spread once all queued tiles have completed.
}

void RenderCache::RequestRendering(DisplayModel* dm, int pageNo) {
    if (dm->pauseRendering) {
        return;
    }
    TilePosition tile(GetTileRes(dm, pageNo), 0, 0);
    // only honor the request if there's a good chance that the
    // rendered tile will actually be used
    if (tile.res > 1) {
        return;
    }

    RequestRendering(dm, pageNo, tile);
    // render both tiles of the first row when splitting a page in four
    // (which always happens on larger displays for Fit Width)
    if (tile.res == 1 && !IsRenderQueueFull()) {
        tile.col = 1;
        RequestRendering(dm, pageNo, tile, false);
    }
}

void RenderCache::DiscardOldVisibleRequests(DisplayModel* dm, int first, int last) {
    ScopedCritSec scope(&requestAccess);
    {
        ScopedCritSec cacheLock(&cacheAccess);
        dm->ultraCacheFirst = first;
        dm->ultraCacheLast = last;
    }
    const int rotation = NormalizeRotation(dm->GetRotation());
    int retained = 0;
    for (int i = 0; i < requestCount; ++i) {
        auto& req = requests[i];
        const bool oldView = req.dm == dm && !req.renderCb && !req.speculative &&
                             (req.pageNo < first || req.pageNo > last ||
                              req.rotation != rotation || req.zoom != dm->GetZoomReal(req.pageNo));
        if (oldView) {
            UltraTrace(UltraEvent::QueueDrop, dm->ultraDocId, req.viewId, req.traceId, req.pageNo,
                       (i64)UltraReason::Stale, 0);
        } else {
            requests[retained++] = req;
        }
    }
    requestCount = retained;
}

/* Render a bitmap for page <pageNo> in <dm>. */
void RenderCache::RequestRendering(DisplayModel* dm, int pageNo, TilePosition tile, bool clearQueueForPage) {
    logvf("RenderCache::RequestRendering: pageNo %d\n", pageNo);
    ScopedCritSec scope(&requestAccess);
    ReportIf(!dm);
    if (!dm || dm->pauseRendering) {
        return;
    }

    int rotation = NormalizeRotation(dm->GetRotation());
    float zoom = dm->GetZoomReal(pageNo);

    if (curReq && (curReq->pageNo == pageNo) && (curReq->dm == dm) && (curReq->tile == tile)) {
        if (!curReq->abort && curReq->zoom == zoom && curReq->rotation == rotation) {
            if (curReq->speculative && curReq->viewId != dm->ultraViewId) {
                UltraTrace(UltraEvent::QueuePromote, dm->ultraDocId, dm->ultraViewId, curReq->traceId, pageNo, 1,
                           curReq->viewId);
            }
            /* we're already rendering exactly the same page */
            return;
        }
        /* Currently rendered page is for the same page but with different zoom
        or rotation, so abort it */
        AbortCurrentRequest();
    }

    // clear requests for tiles of different resolution and invisible tiles
    if (clearQueueForPage) {
        ClearQueueForDisplayModel(dm, pageNo, &tile);
    }

    for (int i = 0; i < requestCount; i++) {
        PageRenderRequest* req = &(requests[i]);
        if ((req->pageNo == pageNo) && (req->dm == dm) && (req->tile == tile)) {
            if ((req->zoom == zoom) && (req->rotation == rotation)) {
                if (req->speculative && req->viewId != dm->ultraViewId) {
                    UltraTrace(UltraEvent::QueuePromote, dm->ultraDocId, dm->ultraViewId, req->traceId, pageNo, 0,
                               req->viewId);
                }
                if (req->speculative && dm->PageVisible(pageNo)) {
                    req->speculative = false;
                }
                /* Request with exactly the same parameters already queued for
                   rendering. Move it to the top of the queue so that it'll
                   be rendered faster. */
                PageRenderRequest tmp;
                tmp = requests[requestCount - 1];
                requests[requestCount - 1] = *req;
                *req = tmp;
            } else {
                // Replace the complete request. Its clip rectangle and priority
                // belong to the old zoom or rotation too.
                UltraTrace(UltraEvent::QueueDrop, dm->ultraDocId, req->viewId, req->traceId, pageNo,
                           (i64)UltraReason::Stale, req->speculative);
                memmove(req, req + 1, sizeof(PageRenderRequest) * (requestCount - i - 1));
                --requestCount;
                break;
            }
            return;
        }
    }

    if (Exists(dm, pageNo, rotation, zoom, &tile)) {
        /* This page has already been rendered in the correct dimensions
           and isn't about to be rerendered in different dimensions */
        return;
    }

    Render(dm, pageNo, rotation, zoom, &tile);
}

void RenderCache::Render(DisplayModel* dm, int pageNo, int rotation, float zoom, RectF pageRect,
                         const OnBitmapRendered& callback) {
    bool ok = Render(dm, pageNo, rotation, zoom, nullptr, &pageRect, &callback);
    if (!ok) {
        callback.Call(nullptr);
    }
}

bool RenderCache::Render(DisplayModel* dm, int pageNo, int rotation, float zoom, TilePosition* tile, RectF* pageRect,
                         const OnBitmapRendered* renderCb, bool speculative) {
    logvf("RenderCache::Render: pageNo %d\n", pageNo);
    ReportIf(!dm);
    if (!dm || dm->pauseRendering) {
        return false;
    }

    ReportIf(!(tile || pageRect && renderCb));
    if (!tile && !(pageRect && renderCb)) {
        return false;
    }

    ScopedCritSec scope(&requestAccess);
    if (!speculative && curReq && !curReq->renderCb) {
        const bool replacesSpeculation = curReq->speculative && curReq->dm != dm;
        const bool leftPage = curReq->dm == dm && !dm->PageVisible(curReq->pageNo);
        if (replacesSpeculation || (leftPage && (curReq->speculative || (ultraMode && dm->PageVisible(pageNo))))) {
            AbortCurrentRequest();
        }
    }
    PageRenderRequest* newRequest;

    /* add request to the queue */
    if (requestCount == MAX_PAGE_REQUESTS) {
        auto& old = requests[0];
        UltraTrace(UltraEvent::QueueDrop, old.dm->ultraDocId, old.viewId, old.traceId, old.pageNo,
                   (i64)UltraReason::QueueFull, old.speculative);
        /* queue is full -> remove the oldest items on the queue */
        if (requests[0].renderCb) {
            requests[0].renderCb->Call(nullptr);
        }
        memmove(&(requests[0]), &(requests[1]), sizeof(PageRenderRequest) * (MAX_PAGE_REQUESTS - 1));
        newRequest = &(requests[MAX_PAGE_REQUESTS - 1]);
    } else {
        newRequest = &(requests[requestCount]);
        requestCount++;
    }
    ReportIf(requestCount > MAX_PAGE_REQUESTS);

    newRequest->dm = dm;
    newRequest->pageNo = pageNo;
    newRequest->rotation = rotation;
    newRequest->zoom = zoom;
    if (tile) {
        newRequest->pageRect = GetTileRectUser(dm->GetEngine(), pageNo, rotation, zoom, *tile);
        newRequest->tile = *tile;
    } else if (pageRect) {
        newRequest->pageRect = *pageRect;
        // can't cache bitmaps that aren't for a given tile
        ReportIf(!renderCb);
    } else {
        CrashMe();
    }
    newRequest->abort = false;
    newRequest->speculative = speculative;
    newRequest->firstView = !speculative && tile && tile->res == 0 && !dm->ultraInitialViewReady &&
                            dm->PageVisible(pageNo);
    newRequest->abortCookie = nullptr;
    newRequest->timestamp = GetTickCount();
    newRequest->renderCb = renderCb;
    newRequest->traceId = UltraNextRequestId();
    newRequest->viewId = dm->ultraViewId;
    newRequest->queuedUs = newRequest->traceId ? UltraNowUs() : 0;
    UltraTrace(UltraEvent::QueueSubmit, dm->ultraDocId, newRequest->viewId, newRequest->traceId, pageNo, speculative,
               requestCount, tile ? tile->res : -1, tile ? tile->row : -1, tile ? tile->col : -1,
               (i64)((double)zoom * 1000000.0));

    SetEvent(startRendering);

    return true;
}

int RenderCache::GetRenderDelay(DisplayModel* dm, int pageNo, TilePosition tile) {
    ScopedCritSec scope(&requestAccess);

    if (curReq && curReq->pageNo == pageNo && curReq->dm == dm && curReq->tile == tile) {
        return GetTickCount() - curReq->timestamp;
    }

    for (int i = 0; i < requestCount; i++) {
        if (requests[i].pageNo == pageNo && requests[i].dm == dm && requests[i].tile == tile) {
            return GetTickCount() - requests[i].timestamp;
        }
    }

    return RENDER_DELAY_UNDEFINED;
}

bool RenderCache::GetNextRequest(PageRenderRequest* req) {
    ScopedCritSec scope(&requestAccess);

    if (requestCount == 0) {
        return false;
    }

    ReportIf(requestCount < 0);
    ReportIf(requestCount > MAX_PAGE_REQUESTS);
    requestCount--;
    *req = requests[requestCount];
    curReq = req;
    if (req->traceId) {
        UltraTrace(UltraEvent::QueueStart, req->dm->ultraDocId, req->viewId, req->traceId, req->pageNo,
                   UltraNowUs() - req->queuedUs, req->speculative, requestCount,
                   req->tile.res, req->tile.row, req->tile.col);
    }
    ReportIf(requestCount < 0);
    ReportIf(req->abort);

    return true;
}

bool RenderCache::ClearCurrentRequest() {
    ScopedCritSec scope(&requestAccess);
    if (curReq) {
        delete curReq->abortCookie;
    }
    curReq = nullptr;

    bool isQueueEmpty = requestCount == 0;
    return isQueueEmpty;
}

/* Wait until rendering of a page beloging to <dm> has finished. */
/* TODO: this might take some time, would be good to show a dialog to let the
   user know he has to wait until we finish */
void RenderCache::CancelRendering(DisplayModel* dm) {
    ClearQueueForDisplayModel(dm);

    for (;;) {
        EnterCriticalSection(&requestAccess);
        if (!curReq || (curReq->dm != dm)) {
            // to be on the safe side
            ClearQueueForDisplayModel(dm);
            LeaveCriticalSection(&requestAccess);
            return;
        }

        AbortCurrentRequest();
        LeaveCriticalSection(&requestAccess);

        /* TODO: busy loop is not good, but I don't have a better idea */
        Sleep(50);
    }
}

void RenderCache::ClearQueueForDisplayModel(DisplayModel* dm, int pageNo, TilePosition* tile) {
    ScopedCritSec scope(&requestAccess);
    int reqCount = requestCount;
    int curPos = 0;
    for (int i = 0; i < reqCount; i++) {
        PageRenderRequest* req = &(requests[i]);
        bool shouldRemove = req->dm == dm && (pageNo == kInvalidPageNo || req->pageNo == pageNo) &&
                            (!tile || req->tile.res != tile->res || !IsTileVisible(dm, req->pageNo, req->tile, 0.5));
        if (i != curPos) {
            requests[curPos] = requests[i];
        }
        if (shouldRemove) {
            UltraTrace(UltraEvent::QueueDrop, req->dm->ultraDocId, req->viewId, req->traceId, req->pageNo,
                       (i64)(tile ? UltraReason::Stale : UltraReason::Cancelled), req->speculative);
            if (req->renderCb) {
                req->renderCb->Call(nullptr);
            }
            requestCount--;
        } else {
            curPos++;
        }
    }
}

void RenderCache::AbortCurrentRequest() {
    ScopedCritSec scope(&requestAccess);
    if (!curReq) {
        return;
    }
    if (!curReq->abort) {
        UltraTrace(UltraEvent::RenderAbort, curReq->dm->ultraDocId, curReq->viewId, curReq->traceId, curReq->pageNo,
                   curReq->speculative);
    }
    if (curReq->abortCookie) {
        curReq->abortCookie->Abort();
    }
    curReq->abort = true;
}

static DWORD WINAPI RenderCacheThread(LPVOID data) {
    RenderCache* cache = (RenderCache*)data;
    PageRenderRequest req;
    RenderedBitmap* bmp;

    for (;;) {
        if (AtomicBoolGet(&cache->shouldExit)) {
            break;
        }
        if (cache->ClearCurrentRequest()) {
            DWORD waitResult = WaitForSingleObject(cache->startRendering, INFINITE);
            if (AtomicBoolGet(&cache->shouldExit)) {
                break;
            }
            // Is it not a page render request?
            if (WAIT_OBJECT_0 != waitResult) {
                continue;
            }
        }

        if (!cache->GetNextRequest(&req)) {
            continue;
        }

        if (!req.speculative && !req.dm->PageVisibleNearby(req.pageNo) && !req.renderCb) {
            UltraTrace(UltraEvent::QueueDrop, req.dm->ultraDocId, req.viewId, req.traceId, req.pageNo,
                       (i64)UltraReason::Stale, req.speculative);
            continue;
        }

        if (req.dm->pauseRendering) {
            UltraTrace(UltraEvent::QueueDrop, req.dm->ultraDocId, req.viewId, req.traceId, req.pageNo,
                       (i64)UltraReason::Inactive, req.speculative);
            if (req.renderCb) {
                req.renderCb->Call(nullptr);
            }
            continue;
        }

        EngineBase* engine = req.dm->GetEngine();
        const bool reuseText = engine->ExtractsTextWhileRendering();
        // MuPDF already traverses page content for links and image positions.
        // Use those glyphs instead of doing another traversal before drawing.
        const u64 beforeText = req.traceId ? UltraNowUs() : 0;
        if (!reuseText && !req.speculative && !req.dm->textCache->HasTextForPage(req.pageNo)) {
            req.dm->textCache->GetTextForPage(req.pageNo);
        }

        ReportIf(req.abortCookie != nullptr);
        RenderPageArgs args(req.pageNo, req.zoom, req.rotation, &req.pageRect, RenderTarget::View, &req.abortCookie);
        args.abortAccess = &cache->requestAccess;
        args.abortRequested = &req.abort;
        PageText extractedText;
        args.extractedText = reuseText && !req.renderCb ? &extractedText : nullptr;
        args.reusePageContents = req.firstView;
        UltraRasterTimings phases{};
        if (req.traceId) {
            phases.clock = UltraNowUs;
            args.timings = &phases;
        }
        const u64 beforeRender = req.traceId ? UltraNowUs() : 0;
        // a previous render might have run a 3rd-party WIC codec that unmasked
        // fp exceptions on this thread, which would crash mupdf float math
        MaskFpExceptions();
        auto timeStart = TimeGet();
        if (req.speculative) {
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        }
        bmp = engine->RenderPage(args);
        const u64 renderedUs = req.traceId ? UltraNowUs() : 0;
        if (req.speculative) {
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
        }
        if (extractedText.text) {
            req.dm->textCache->TryStorePageText(req.pageNo, extractedText);
        }
        FreePageText(&extractedText);
        ScopedCritSec requestLock(&cache->requestAccess);
        const u64 afterRenderLock = req.traceId ? UltraNowUs() : 0;
        const auto outcome = req.abort ? UltraReason::Cancelled :
                             bmp && bmp->IsValid() ? UltraReason::Ready : UltraReason::RenderFailed;
        if (req.traceId && phases.width > 0 && phases.height > 0) {
            UltraTrace(UltraEvent::PageLoad, req.dm->ultraDocId, req.viewId, req.traceId, req.pageNo, phases.pageLoadUs,
                       phases.pageLockUs, phases.metadataUs, phases.renderLockUs, req.speculative);
            UltraTrace(UltraEvent::Raster, req.dm->ultraDocId, req.viewId, req.traceId, req.pageNo, phases.surfaceUs,
                       phases.drawUs, phases.bitmapUs, phases.width, phases.height, req.speculative);
        }
        u64 colorUs = 0;
        defer {
            if (req.traceId) {
                UltraTrace(UltraEvent::RenderDone, req.dm->ultraDocId, req.viewId, req.traceId, req.pageNo,
                           renderedUs - beforeRender, beforeRender - beforeText, colorUs, (i64)outcome, req.speculative,
                           afterRenderLock - renderedUs);
            }
        };
        if (req.abort) {
            delete bmp;
            if (req.renderCb) {
                req.renderCb->Call(nullptr);
            }
            continue;
        }
        auto durMs = TimeSinceInMs(timeStart);
        if (durMs > 100) {
            logvf("Slow rendering: %.2f ms\n", (float)durMs);
        }

        if (req.renderCb) {
            // the callback must free the RenderedBitmap
            req.renderCb->Call(bmp);
            // req.renderCb = (RenderingCallback*)1; // will crash if accessed again, which should not happen
        } else {
            // don't replace colors for individual images
            if (bmp && !engine->IsImageCollection()) {
                const u64 beforeColors = req.traceId ? UltraNowUs() : 0;
                UpdateBitmapColors(bmp->GetBitmap(), cache->textColor, cache->backgroundColor);
                if (req.traceId) {
                    colorUs = UltraNowUs() - beforeColors;
                }
            }
            cache->Add(req, bmp);
            if (!req.speculative || req.dm->PageVisible(req.pageNo)) {
                req.dm->RepaintDisplay();
            }
        }
        ResetTempAllocator();
    }
    logf("RenderCacheThread: exiting\n");
    DestroyTempAllocator();
    return 0;
}

// TODO: conceptually, RenderCache is not the right place for code that paints
//       (this is the only place that knows about Tiles, though)
int RenderCache::PaintTile(HDC hdc, Rect bounds, DisplayModel* dm, int pageNo, TilePosition tile, Rect tileOnScreen,
                           bool renderMissing, bool* renderOutOfDateCue, bool* renderedReplacement) {
    float zoom = dm->GetZoomReal(pageNo);
    const bool trace = renderMissing && dm->ultraDocId;
    const u64 lookupStarted = trace ? UltraNowUs() : 0;
    BitmapCacheEntry* entry = Find(dm, pageNo, dm->GetRotation(), zoom, &tile);
    const bool exactMatch = entry && !entry->outOfDate;
    int renderDelay = 0;

    if (!entry) {
        if (!isRemoteSession && !gGlobalPrefs->ultraMissedPageWarning && !gGlobalPrefs->ultraCacheEnabled) {
            if (renderedReplacement) {
                *renderedReplacement = true;
            }
            entry = Find(dm, pageNo, dm->GetRotation(), kInvalidZoom, &tile);
        }
        renderDelay = GetRenderDelay(dm, pageNo, tile);
        if (renderMissing && RENDER_DELAY_UNDEFINED == renderDelay && !IsRenderQueueFull()) {
            RequestRendering(dm, pageNo, tile);
        }
    }
    RenderedBitmap* renderedBmp = entry ? entry->bitmap : nullptr;
    HBITMAP hbmp = renderedBmp ? renderedBmp->GetBitmap() : nullptr;
    if (trace) {
        const auto result = !entry ? UltraReason::CacheMiss : !hbmp ? UltraReason::RenderFailed :
                            exactMatch ? UltraReason::CacheHit : UltraReason::Fallback;
        UltraTrace(UltraEvent::TileLookup, dm->ultraDocId, dm->ultraViewId, entry ? entry->traceRequest : 0, pageNo,
                   (i64)result, tile.res, tile.row, tile.col, entry && entry->prefetched, UltraNowUs() - lookupStarted);
    }

    if (!hbmp) {
        if (entry && !(renderedBmp && ReduceTileSize())) {
            renderDelay = RENDER_DELAY_FAILED;
        } else if (0 == renderDelay) {
            renderDelay = 1;
        }

        if (entry) {
            DropCacheEntry(entry);
        }
        return renderDelay;
    }

    const u64 blitStarted = trace ? UltraNowUs() : 0;
    HDC bmpDC = CreateCompatibleDC(hdc);
    BOOL painted = FALSE;
    if (bmpDC) {
        Size bmpSize = renderedBmp->GetSize();
        int xSrc = -std::min(tileOnScreen.x, 0);
        int ySrc = -std::min(tileOnScreen.y, 0);
        float factor = std::min(1.0f * bmpSize.dx / tileOnScreen.dx, 1.0f * bmpSize.dy / tileOnScreen.dy);

        HGDIOBJ prevBmp = SelectObject(bmpDC, hbmp);
        int xDst = bounds.x;
        int yDst = bounds.y;
        int dxDst = bounds.dx;
        int dyDst = bounds.dy;
        if (factor != 1.0f) {
            xSrc = (int)(xSrc * factor);
            ySrc = (int)(ySrc * factor);
            int dxSrc = (int)(bounds.dx * factor);
            int dySrc = (int)(bounds.dy * factor);
            painted = StretchBlt(hdc, xDst, yDst, dxDst, dyDst, bmpDC, xSrc, ySrc, dxSrc, dySrc, SRCCOPY);
        } else {
            painted = BitBlt(hdc, xDst, yDst, dxDst, dyDst, bmpDC, xSrc, ySrc, SRCCOPY);
        }

        SelectObject(bmpDC, prevBmp);
        DeleteDC(bmpDC);

        if (gShowTileLayout) {
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(0xff, 0xff, 0x00));
            HGDIOBJ oldPen = SelectObject(hdc, pen);
            DrawRect(hdc, bounds);
            DeletePen(SelectObject(hdc, oldPen));
        }
    }

    if (entry->outOfDate) {
        if (renderOutOfDateCue) {
            *renderOutOfDateCue = true;
        }
        ReportIf(renderedReplacement && !*renderedReplacement);
    }

    if (painted) {
        ScopedCritSec cacheLock(&cacheAccess);
        entry->lastPaint = GetTickCount64();
    }
    if (trace) {
        UltraTrace(UltraEvent::TileBlit, dm->ultraDocId, dm->ultraViewId, entry->traceRequest, pageNo,
                   UltraNowUs() - blitStarted, bounds.dx, bounds.dy, painted != FALSE, entry->prefetched, exactMatch);
    }
    DropCacheEntry(entry);
    return painted ? 0 : RENDER_DELAY_FAILED;
}

static int cmpTilePosition(const void* a, const void* b) {
    const TilePosition *ta = (const TilePosition*)a, *tb = (const TilePosition*)b;
    return ta->res != tb->res ? ta->res - tb->res : ta->row != tb->row ? ta->row - tb->row : ta->col - tb->col;
}

int RenderCache::Paint(HDC hdc, Rect bounds, DisplayModel* dm, int pageNo, PageInfo* pageInfo,
                       bool* renderOutOfDateCue, bool* exactPaint) {
    ReportIf(!pageInfo->shown || 0.0 == pageInfo->visibleRatio);

#if 0
    auto timeStart = TimeGet();
    defer {
        auto dur = TimeSinceInMs(timeStart);
        logvf("RenderCache::Paint() pageNo: %d, bounds={%d,%d,%d,%d} in %.2f ms\n", pageNo, bounds.x, bounds.y, bounds.dx,
             bounds.dy, dur);
    };
#endif

    if (!dm->ShouldCacheRendering(pageNo)) {
        int rotation = dm->GetRotation();
        float zoom = dm->GetZoomReal(pageNo);
        bounds = pageInfo->pageOnScreen.Intersect(bounds);

        RectF area = ToRectF(bounds);
        area.Offset(-pageInfo->pageOnScreen.x, -pageInfo->pageOnScreen.y);
        area = dm->GetEngine()->Transform(area, pageNo, zoom, rotation, true);

        RenderPageArgs args(pageNo, zoom, rotation, &area);
        RenderedBitmap* bmp = dm->GetEngine()->RenderPage(args);
        bool success = bmp && bmp->IsValid() && bmp->Blit(hdc, bounds);
        delete bmp;

        if (exactPaint) {
            *exactPaint = success;
        }
        return success ? 0 : RENDER_DELAY_FAILED;
    }

    int rotation = dm->GetRotation();
    float zoom = dm->GetZoomReal(pageNo);
    USHORT targetRes = GetTileRes(dm, pageNo);
    USHORT maxRes = GetMaxTileRes(dm, pageNo, rotation);
    if (maxRes < targetRes) {
        maxRes = targetRes;
    }

    const bool exactOnly = gGlobalPrefs->ultraCacheEnabled || gGlobalPrefs->ultraMissedPageWarning;
    Vec<TilePosition> queue;
    queue.Append(TilePosition(0, 0, 0));
    int renderDelayMin = RENDER_DELAY_UNDEFINED;
    bool neededScaling = false;
    int exactTiles = 0;
    int exactPending = 0;

    while (queue.size() > 0) {
        TilePosition tile = queue.PopAt(0);
        Rect tileOnScreen = GetTileOnScreen(dm->GetEngine(), pageNo, rotation, zoom, tile, pageInfo->pageOnScreen);
        if (tileOnScreen.IsEmpty()) {
            // display an error message when only empty tiles should be drawn (i.e. on page loading errors)
            renderDelayMin = std::min(RENDER_DELAY_FAILED, renderDelayMin);
            continue;
        }
        tileOnScreen = pageInfo->pageOnScreen.Intersect(tileOnScreen);
        Rect isect = bounds.Intersect(tileOnScreen);
        if (isect.IsEmpty()) {
            continue;
        }

        bool isTargetRes = tile.res == targetRes;
        int renderDelay = RENDER_DELAY_UNDEFINED;
        if (!exactOnly || isTargetRes) {
            renderDelay = PaintTile(hdc, isect, dm, pageNo, tile, tileOnScreen, isTargetRes, renderOutOfDateCue,
                                    isTargetRes ? &neededScaling : nullptr);
        }
        if (!(isTargetRes && 0 == renderDelay) && tile.res < (exactOnly ? targetRes : maxRes)) {
            queue.Append(TilePosition(tile.res + 1, tile.row * 2, tile.col * 2));
            queue.Append(TilePosition(tile.res + 1, tile.row * 2, tile.col * 2 + 1));
            queue.Append(TilePosition(tile.res + 1, tile.row * 2 + 1, tile.col * 2));
            queue.Append(TilePosition(tile.res + 1, tile.row * 2 + 1, tile.col * 2 + 1));
        }
        if (isTargetRes && renderDelay != 0) {
            neededScaling = true;
            if (exactPending != RENDER_DELAY_FAILED) {
                exactPending = renderDelay == RENDER_DELAY_FAILED ? renderDelay : std::max(exactPending, renderDelay);
            }
        }
        if (isTargetRes && renderDelay == 0) {
            ++exactTiles;
        }
        if (renderDelay == RENDER_DELAY_FAILED || renderDelayMin == RENDER_DELAY_FAILED) {
            renderDelayMin = RENDER_DELAY_FAILED;
        } else {
            renderDelayMin = std::min(renderDelay, renderDelayMin);
        }
        // paint tiles from left to right from top to bottom
        if (tile.res > 0 && queue.size() > 0 && tile.res < queue.at(0).res) {
            queue.Sort(cmpTilePosition);
        }
    }

    if (gConserveMemory && !gGlobalPrefs->ultraCacheEnabled) {
        if (!neededScaling) {
            if (renderOutOfDateCue) {
                *renderOutOfDateCue = false;
            }
            // free tiles with different resolution
            TilePosition tile(targetRes, (USHORT)-1, 0);
            logvf("RenderCache::Paint: calling FreePage() pageNo: %d\n", pageNo);
            FreePage(dm, pageNo, &tile);
        }
        FreeNotVisible();
    }

    if (exactPaint) {
        *exactPaint = exactTiles > 0 && !neededScaling && renderDelayMin != RENDER_DELAY_FAILED;
    }
    if (exactOnly && exactPending != 0) {
        return exactPending;
    }
    return renderDelayMin;
}

void RenderCache::LogCacheSize() {
    ScopedCritSec scope(&cacheAccess);
    i64 size = 0;
    for (int i = 0; i < cacheCount; i++) {
        BitmapCacheEntry* e = cache[i];
        if (e->bitmap) {
            i64 bs = BlittableBitmapByteSize(e->bitmap);
            size += bs;
        }
    }
    logValueSize("bitmapCache", size);
}
