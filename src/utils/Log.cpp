/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "utils/BaseUtil.h"
#include "utils/ThreadUtil.h"
#include "utils/ScopedWin.h"
#include "utils/WinUtil.h"
#include "utils/FileUtil.h"

#include "../SiporaConfig.h"

constexpr const char* kPipeName = SIPORA_LOG_PIPE;

const char* gLogAppName = kAppName;

Mutex gLogMutex;

// we use HeapAllocator because we can do logging during crash handling
// where we want to avoid allocator deadlocks by calling malloc()
HeapAllocator* gLogAllocator = nullptr;

str::Str* gLogBuf = nullptr;
bool gLogToConsole = false;
// we always log if IsDebuggerPresent()
// this forces logging to debuger always
bool gLogToDebugger = false;
// meant to avoid doing stuff during crash reporting
// will log to debugger (if no need for formatting)
bool gReducedLogging = false;
// when main thread exists other threads might still
// try to log. when true, this stops logging
bool gDestroyedLogging = false;

// if true, doesn't log if the same text has already been logged
// reduces logging but also can be confusing i.e. log lines are not showing up
bool gSkipDuplicateLines = false;

bool gLogToPipe = false;
HANDLE hLogPipe = INVALID_HANDLE_VALUE;

char* gLogFilePath = nullptr;

static constexpr char kUtf8Bom[] = "\xEF\xBB\xBF";

static bool WriteLogText(FILE* file, const char* text, size_t size) {
    const char* end = text + size;
    while (text < end) {
        const char* newline = (const char*)memchr(text, '\n', end - text);
        if (!newline) {
            size_t remaining = end - text;
            return fwrite(text, 1, remaining, file) == remaining;
        }
        const char* lineEnd = newline > text && newline[-1] == '\r' ? "\n" : "\r\n";
        size_t lineSize = newline - text;
        if (fwrite(text, 1, lineSize, file) != lineSize || fputs(lineEnd, file) == EOF) {
            return false;
        }
        text = newline + 1;
    }
    return true;
}

// 1 MB - 128 to stay under 1 MB even after appending (an estimate)
constexpr int kMaxLogBuf = 1024 * 1024 - 128;

#if 0
// TODO: add more codes
static const char* getWinError(DWORD errCode) {
#define V(err) \
    case err:  \
        return #err
    switch (errCode) {
        V(ERROR_PIPE_LOCAL);
        V(ERROR_BAD_PIPE);
        V(ERROR_PIPE_BUSY);
        V(ERROR_NO_DATA);
        V(ERROR_PIPE_NOT_CONNECTED);
        V(ERROR_MORE_DATA);
        V(ERROR_NO_WORK_DONE);
    }
    return "error code unknown";
#undef V
}
#endif

static LARGE_INTEGER lastPipeOpenTryTime = {};

static void maybeOpenLogPipe() {
    // only re-try every 10 secs to minimize cost because pipe is rarely
    // opened and logging is frequent
    if (lastPipeOpenTryTime.QuadPart != 0) {
        LARGE_INTEGER freq;
        QueryPerformanceFrequency(&freq);
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        double diffSecs =
            static_cast<double>(now.QuadPart - lastPipeOpenTryTime.QuadPart) / static_cast<double>(freq.QuadPart);
        if (diffSecs < 10.0f) {
            return;
        }
    }
    QueryPerformanceCounter(&lastPipeOpenTryTime);
    hLogPipe = CreateFileW(ToWStrTemp(kPipeName), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    // TODO: retry if ERROR_PIPE_BUSY?
}

static void logToPipe(const char* s, size_t n = 0) {
    if (!gLogToPipe) return;
    if (!s || (*s == 0)) {
        return;
    }
    if (n == 0) {
        n = str::Len(s);
    }

    DWORD cbWritten = 0;
    BOOL ok = false;
    bool didConnect = false;
    if (!IsValidHandle(hLogPipe)) {
        maybeOpenLogPipe();
        if (!IsValidHandle(hLogPipe)) {
            return;
        }
        didConnect = true;
    }

    // TODO: do I need this if I don't read from the pipe?
    DWORD mode = PIPE_READMODE_MESSAGE;
    ok = SetNamedPipeHandleState(hLogPipe, &mode, nullptr, nullptr);
    if (!ok) {
        OutputDebugStringA("logPipe: SetNamedPipeHandleState() failed\n");
    }

    if (didConnect) {
        // logview accepts logging from anyone, so announce ourselves
        TempStr initialMsg = str::FormatTemp("app: %s\n", gLogAppName);
        WriteFile(hLogPipe, initialMsg, (DWORD)str::Len(initialMsg), &cbWritten, nullptr);
    }

    DWORD cb = (DWORD)n;
    // TODO: what happens when we write more than the server can read?
    // should I loop if cbWritten < cb?
    ok = WriteFile(hLogPipe, s, cb, &cbWritten, nullptr);
    if (!ok) {
#if 0
        DWORD err = GetLastError();
        OutputDebugStringA("logPipe: WriteFile() failed with error: ");
        char buf[256]{};
        snprintf(buf, sizeof(buf) - 1, "%d %s\n", (int)err, getWinError(err));
        OutputDebugStringA(buf);
#endif
        CloseHandle(hLogPipe);
        hLogPipe = INVALID_HANDLE_VALUE;
    }
}

// to use in
void logPipe(const char* fmt, ...) {
    if (!gLogToPipe) return;
    va_list args;
    va_start(args, fmt);
    AutoFreeStr s = str::FmtV(fmt, args);
    logToPipe(s.Get());
    va_end(args);
}

// verbose log, only to pipe
// used to log to debugger but 10x shows it and is really slow
void logv(const char* s) {
    // if (gLogToDebugger || IsDebuggerPresent()) {
    //     OutputDebugStringA(s);
    // }
    logToPipe(s);
}

void logvf(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    AutoFreeStr s = str::FmtV(fmt, args);
    logv(s.Get());
    va_end(args);
}

// logs value that is byte size to pipe
void logValueSize(const char* name, i64 v) {
    TempStr s = str::FormatTemp(":v %s size %lld\n", name, v);
    logToPipe(s);
}

static void log2(const char* s, bool always) {
    bool skipLog = !always && gSkipDuplicateLines && gLogBuf && gLogBuf->Contains(s);

    if (!skipLog) {
        // in reduced logging mode, we do want to log to at least the debugger
        if (gLogToDebugger || IsDebuggerPresent() || gReducedLogging) {
            OutputDebugStringA(s);
        }
    }
    if (gDestroyedLogging) {
        return;
    }
    if (gReducedLogging) {
        // if the pipe already connected, do log to it even if disabled
        // we do want easy logging, just want to reduce doing stuff
        // that can break crash handling
        if (gLogToPipe && IsValidHandle(hLogPipe)) {
            logToPipe(s);
        }
        return;
    }
    gLogMutex.Lock();

    InterlockedIncrement(&gAllowAllocFailure);
    defer {
        InterlockedDecrement(&gAllowAllocFailure);
    };

    if (!gLogBuf) {
        gLogAllocator = new HeapAllocator();
        gLogBuf = new str::Str(32 * 1024, gLogAllocator);
    } else {
        if (gLogBuf->Size() > kMaxLogBuf) {
            // TODO: use gLogBuf->Clear(), which doesn't free the allocated space
            gLogBuf->Reset();
        }
    }

    size_t n = str::Len(s);

    // when skipping, we skip buf (crash reports) and console
    // but write to file and logview
    if (!skipLog) {
        gLogBuf->Append(s, n);
    }

    if (!skipLog && gLogToConsole) {
        fwrite(s, 1, n, stdout);
        fflush(stdout);
    }

    if (gLogFilePath) {
        auto f = _wfopen(ToWStrTemp(gLogFilePath), L"ab");
        if (f != nullptr) {
            WriteLogText(f, s, n);
            fclose(f);
        }
    }
    logToPipe(s, n);
    gLogMutex.Unlock();
}

void log(const char* s) {
    log2(s, false);
}

void loga(const char* s) {
    if (gDestroyedLogging) {
        return;
    }
    log2(s, true);
}

void logf(const char* fmt, ...) {
    if (gReducedLogging || gDestroyedLogging) {
        return;
    }

    va_list args;
    va_start(args, fmt);
    AutoFreeStr s = str::FmtV(fmt, args);
    log2(s.Get(), false);
    va_end(args);
}

void logfa(const char* fmt, ...) {
    if (gDestroyedLogging) {
        return;
    }

    va_list args;
    va_start(args, fmt);
    char* s = str::FmtV(fmt, args);
    log2(s, true);
    str::Free(s);
    va_end(args);
}

void StartLogToFile(const char* path, bool removeIfExists) {
    gLogMutex.Lock();
    defer { gLogMutex.Unlock(); };
    ReportIf(gLogFilePath);
    if (removeIfExists || file::GetSize(path) <= 0) {
        if (!file::WriteFile(path, {(const u8*)kUtf8Bom, sizeof(kUtf8Bom) - 1})) {
            return;
        }
    }
    gLogFilePath = str::Dup(path);
}

void StopLogToFile() {
    gLogMutex.Lock();
    str::FreePtr(&gLogFilePath);
    gLogMutex.Unlock();
}

bool WriteCurrentLogToFile(const char* path, const char* firstLine) {
    gLogMutex.Lock();
    defer { gLogMutex.Unlock(); };
    if (!gLogBuf || gLogBuf->Size() == 0) {
        return false;
    }
    if (!dir::CreateForFile(path)) {
        return false;
    }
    FILE* file = _wfopen(ToWStrTemp(path), L"wb");
    if (!file) {
        return false;
    }
    const char* text = gLogBuf->Get();
    const char* start = firstLine ? str::Find(text, firstLine) : nullptr;
    start = start ? start : text;
    bool ok = fwrite(kUtf8Bom, 1, sizeof(kUtf8Bom) - 1, file) == sizeof(kUtf8Bom) - 1 &&
              WriteLogText(file, start, gLogBuf->Size() - (start - text));
    return fclose(file) == 0 && ok;
}

void DestroyLogging() {
    gDestroyedLogging = true;
    gLogMutex.Lock();
    delete gLogBuf;
    gLogBuf = nullptr;
    delete gLogAllocator;
    gLogAllocator = nullptr;
    gLogMutex.Unlock();
    str::FreePtr(&gLogFilePath);
}
