/* Local performance diagnostics for SumatraPDF Ultra. License: GPLv3 */
#pragma once

enum class UltraEvent {
    Session, Resources, Dropped, DocumentOpen, DocumentClose,
    Viewport, Relayout, Frame, Presented, ViewSuperseded, Missed,
    PrefetchState, PrefetchBatch, CacheState, CacheStore, CacheDrop, TileLookup, TileBlit,
    QueueSubmit, QueueStart, QueuePromote, QueueDrop, RenderAbort, RenderDone,
    PageLoad, Raster, Chrome, WindowExposure,
};

enum class UltraReason {
    Ready, Disabled, Inactive, Debounce, Idle, Power, NoViewport, Busy,
    Pressure, HighZoom, BitmapBudget, HandleBudget, MemoryUnavailable, InvalidSize,
    QueueFull, Stale, Cancelled, CacheHit, CacheMiss, Fallback, RenderFailed,
    Completed, DocumentClosed,
    IdleTrim, PressureTrim, Capacity, Obsolete,
};

// Timings belong to one render call. The engine fills the fields it supports.
struct UltraRasterTimings {
    u64 (*clock)() = nullptr;
    u64 pageLoadUs = 0;
    u64 pageLockUs = 0;
    u64 metadataUs = 0;
    u64 renderLockUs = 0;
    u64 surfaceUs = 0;
    u64 drawUs = 0;
    u64 bitmapUs = 0;
    int width = 0;
    int height = 0;
};

bool UltraDiagnosticsEnabled();
u64 UltraNowUs();
u64 UltraNextRequestId();
void StartUltraDiagnostics(const WCHAR* profileDir);
void StopUltraDiagnostics();
void UltraTrace(UltraEvent event, u64 doc = 0, u64 view = 0, u64 request = 0, int page = 0,
                i64 a = 0, i64 b = 0, i64 c = 0, i64 d = 0, i64 e = 0, i64 f = 0);
