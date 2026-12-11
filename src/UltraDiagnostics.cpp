/* Local performance diagnostics for SumatraPDF Ultra. License: GPLv3 */

#include "utils/BaseUtil.h"
#include "UltraDiagnostics.h"

#include <atomic>
#include <cstdio>
#include <psapi.h>
#include <string>

namespace {

constexpr size_t kTraceCapacity = 16384;
constexpr u64 kTraceMaxBytes = 8 * 1024 * 1024;
constexpr char kTraceHeader[] = "session,t_us,event,doc,view,request,page,a,b,c,d,e,f\r\n";

constexpr const char* kEventNames[] = {
    "session", "resources", "dropped", "document_open", "document_close",
    "viewport", "relayout", "frame", "presented", "view_superseded", "missed",
    "prefetch_state", "prefetch_batch", "cache_state", "cache_store", "cache_drop", "tile_lookup", "tile_blit",
    "queue_submit", "queue_start", "queue_promote", "queue_drop", "render_abort", "render_done",
    "page_load", "raster", "chrome", "window_exposure",
};
static_assert(dimof(kEventNames) == (size_t)UltraEvent::WindowExposure + 1);

struct TraceRow {
    u64 time;
    u64 doc;
    u64 view;
    u64 request;
    UltraEvent event;
    int page;
    i64 values[6];
};

SRWLOCK gTraceLock = SRWLOCK_INIT;
TraceRow gTraceRows[kTraceCapacity];
size_t gTraceHead = 0;
size_t gTraceSize = 0;
std::atomic<u64> gTraceDropped{0};
std::atomic<u64> gTraceRequest{0};
std::atomic<bool> gTraceEnabled{false};
HANDLE gTraceStop = nullptr;
HANDLE gTraceThread = nullptr;
std::wstring gTraceDirectory;
u64 gTraceFrequency = 0;
u64 gTraceStart = 0;
u64 gTraceSession = 0;

u64 FileTimeValue(const FILETIME& value) {
    return (u64)value.dwHighDateTime << 32 | value.dwLowDateTime;
}

void AppendRow(std::string& csv, const TraceRow& row) {
    char line[352];
    const auto& val = row.values;
    const int len = snprintf(line, sizeof(line), "%llu,%llu,%s,%llu,%llu,%llu,%d,%lld,%lld,%lld,%lld,%lld,%lld\r\n",
                             gTraceSession, row.time, kEventNames[(size_t)row.event], row.doc, row.view, row.request,
                             row.page, val[0], val[1], val[2], val[3], val[4], val[5]);
    if (len > 0 && len < sizeof(line)) {
        csv.append(line, len);
    }
}

void AppendResources(std::string& csv) {
    const HANDLE process = GetCurrentProcess();
    PROCESS_MEMORY_COUNTERS_EX memory{};
    memory.cb = sizeof(memory);
    K32GetProcessMemoryInfo(process, (PROCESS_MEMORY_COUNTERS*)&memory, sizeof(memory));
    FILETIME creation{}, exit{}, kernel{}, user{};
    GetProcessTimes(process, &creation, &exit, &kernel, &user);
    FILETIME systemIdle{}, systemKernel{}, systemUser{};
    GetSystemTimes(&systemIdle, &systemKernel, &systemUser);
    const u64 total = FileTimeValue(systemKernel) + FileTimeValue(systemUser);
    const u64 busy = total - FileTimeValue(systemIdle);
    AppendRow(csv, {UltraNowUs(), 0, 0, 0, UltraEvent::Resources, 0,
                    {(i64)memory.PrivateUsage, (i64)memory.WorkingSetSize,
                     (i64)(FileTimeValue(kernel) + FileTimeValue(user)), (i64)busy, (i64)total,
                     GetGuiResources(process, GR_GDIOBJECTS)}});
}

bool WriteAll(HANDLE file, const char* data, DWORD count) {
    DWORD written = 0;
    return WriteFile(file, data, count, &written, nullptr) && written == count;
}

HANDLE TraceFile(const std::wstring& current, const std::wstring& previous, size_t nextSize) {
    constexpr DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    HANDLE file = CreateFileW(current.c_str(), FILE_APPEND_DATA, share, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                              nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return file;
    }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size)) {
        CloseHandle(file);
        return INVALID_HANDLE_VALUE;
    }
    if ((u64)size.QuadPart + nextSize > kTraceMaxBytes) {
        CloseHandle(file);
        if (!MoveFileExW(current.c_str(), previous.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            return INVALID_HANDLE_VALUE;
        }
        file = CreateFileW(current.c_str(), FILE_APPEND_DATA, share, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL,
                           nullptr);
        size.QuadPart = 0;
    }
    if (file != INVALID_HANDLE_VALUE && size.QuadPart == 0 &&
        !WriteAll(file, kTraceHeader, sizeof(kTraceHeader) - 1)) {
        CloseHandle(file);
        return INVALID_HANDLE_VALUE;
    }
    return file;
}

DWORD WINAPI TraceWriter(void*) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    SetThreadPriorityBoost(GetCurrentThread(), TRUE);
    const std::wstring current = gTraceDirectory + L"\\ultra-performance.csv";
    const std::wstring previous = gTraceDirectory + L"\\ultra-performance.previous.csv";
    u64 pathHash = 14695981039346656037ull;
    for (WCHAR ch : gTraceDirectory) {
        const WCHAR lower = ch >= L'A' && ch <= L'Z' ? (WCHAR)(ch + L'a' - L'A') : ch;
        pathHash = (pathHash ^ lower) * 1099511628211ull;
    }
    const std::wstring mutexName = L"Local\\SumatraPDF.Ultra.Performance." + std::to_wstring(pathHash);
    HANDLE mutex = CreateMutexW(nullptr, FALSE, mutexName.c_str());
    if (!mutex) {
        return 0;
    }

    std::string csv;
    csv.reserve(1024 * 128);
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    GlobalMemoryStatusEx(&memory);
    AppendRow(csv, {0, 0, 0, 0, UltraEvent::Session, 0,
                    {1, GetActiveProcessorCount(ALL_PROCESSOR_GROUPS), (i64)memory.ullTotalPhys,
                     GetCurrentProcessId(), 1, 0}});

    for (;;) {
        const bool stopping = WaitForSingleObject(gTraceStop, 1000) != WAIT_TIMEOUT;
        DWORD access = WaitForSingleObject(mutex, 25);
        if (access == WAIT_OBJECT_0 || access == WAIT_ABANDONED) {
            // Drain in short batches. Formatting and I/O happen after releasing the trace lock.
            TraceRow batch[256];
            for (size_t round = 0; round < kTraceCapacity / dimof(batch); ++round) {
                AcquireSRWLockExclusive(&gTraceLock);
                const size_t count = std::min(dimof(batch), gTraceSize);
                for (size_t i = 0; i < count; ++i) {
                    batch[i] = gTraceRows[gTraceHead];
                    gTraceHead = (gTraceHead + 1) % kTraceCapacity;
                }
                gTraceSize -= count;
                ReleaseSRWLockExclusive(&gTraceLock);
                for (size_t i = 0; i < count; ++i) {
                    AppendRow(csv, batch[i]);
                }
                if (count < dimof(batch)) {
                    break;
                }
            }
            const u64 lost = gTraceDropped.exchange(0);
            if (lost) {
                AppendRow(csv, {UltraNowUs(), 0, 0, 0, UltraEvent::Dropped, 0, {(i64)lost}});
            }
            AppendResources(csv);
            HANDLE file = TraceFile(current, previous, csv.size());
            if (file != INVALID_HANDLE_VALUE) {
                WriteAll(file, csv.data(), (DWORD)csv.size());
                CloseHandle(file);
            }
            csv.clear();
            ReleaseMutex(mutex);
        }
        if (stopping) {
            break;
        }
    }
    CloseHandle(mutex);
    return 0;
}

} // namespace

bool UltraDiagnosticsEnabled() {
    return gTraceEnabled.load(std::memory_order_relaxed);
}

u64 UltraNowUs() {
    if (!gTraceFrequency) {
        return 0;
    }
    LARGE_INTEGER current{};
    QueryPerformanceCounter(&current);
    const u64 ticks = current.QuadPart - gTraceStart;
    const u64 seconds = ticks / gTraceFrequency;
    return seconds * 1000000 + (ticks % gTraceFrequency) * 1000000 / gTraceFrequency;
}

u64 UltraNextRequestId() {
    return UltraDiagnosticsEnabled() ? gTraceRequest.fetch_add(1, std::memory_order_relaxed) + 1 : 0;
}

void StartUltraDiagnostics(const WCHAR* profileDir) {
    if (!profileDir || !*profileDir || gTraceThread) {
        return;
    }
    LARGE_INTEGER tick{}, frequency{};
    if (!QueryPerformanceFrequency(&frequency) || !QueryPerformanceCounter(&tick)) {
        return;
    }
    gTraceDirectory = profileDir;
    gTraceFrequency = frequency.QuadPart;
    gTraceStart = tick.QuadPart;
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    gTraceSession = FileTimeValue(now);
    gTraceStop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!gTraceStop) {
        return;
    }
    gTraceThread = CreateThread(nullptr, 0, TraceWriter, nullptr, 0, nullptr);
    if (!gTraceThread) {
        CloseHandle(gTraceStop);
        gTraceStop = nullptr;
        return;
    }
    gTraceEnabled.store(true, std::memory_order_release);
}

void StopUltraDiagnostics() {
    if (!gTraceThread) {
        return;
    }
    gTraceEnabled.store(false, std::memory_order_relaxed);
    SetEvent(gTraceStop);
    if (WaitForSingleObject(gTraceThread, 1000) == WAIT_OBJECT_0) {
        CloseHandle(gTraceThread);
        CloseHandle(gTraceStop);
        gTraceThread = nullptr;
        gTraceStop = nullptr;
    }
}

void UltraTrace(UltraEvent event, u64 doc, u64 view, u64 request, int page, i64 a, i64 b, i64 c, i64 d, i64 e, i64 f) {
    if (!gTraceEnabled.load(std::memory_order_acquire)) {
        return;
    }
    const u64 now = UltraNowUs();
    if (!TryAcquireSRWLockExclusive(&gTraceLock)) {
        gTraceDropped.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    if (gTraceSize == kTraceCapacity) {
        gTraceHead = (gTraceHead + 1) % kTraceCapacity;
        --gTraceSize;
        gTraceDropped.fetch_add(1, std::memory_order_relaxed);
    }
    size_t idx = (gTraceHead + gTraceSize) % kTraceCapacity;
    gTraceRows[idx] = {now, doc, view, request, event, page, {a, b, c, d, e, f}};
    ++gTraceSize;
    ReleaseSRWLockExclusive(&gTraceLock);
}
