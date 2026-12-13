/* SiporaPDF: leaving another app's package at startup. License: GPLv3. */

#include <windows.h>
#include <shlobj.h>
#include <exdisp.h>
#include <shldisp.h>
#include <stdio.h>

#include "SiporaPackage.h"

// how long the original process waits for the new one to answer, and then for it to handle the command line
constexpr DWORD kAnswerTimeoutMs = 15 * 1000;
constexpr DWORD kDoneTimeoutMs = 120 * 1000;

// the mutex the new process holds until it has handled the command line
static HANDLE gRestartBusy = nullptr;

using GetCurrentPackageNameFn = LONG(WINAPI*)(UINT32*, PWSTR);

bool HasPackageIdentity(WCHAR* familyName, int familyNameCap) {
    if (familyName && familyNameCap > 0) {
        familyName[0] = 0;
    }
    HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    if (!kernel) {
        return false;
    }
    auto fullName = (GetCurrentPackageNameFn)(void*)GetProcAddress(kernel, "GetCurrentPackageFullName");
    if (!fullName) {
        return false;
    }
    UINT32 len = 0;
    LONG res = fullName(&len, nullptr);
    if (res != ERROR_SUCCESS && res != ERROR_INSUFFICIENT_BUFFER) {
        return false;
    }
    if (familyName && familyNameCap > 0) {
        auto family = (GetCurrentPackageNameFn)(void*)GetProcAddress(kernel, "GetCurrentPackageFamilyName");
        UINT32 n = (UINT32)familyNameCap;
        if (!family || family(&n, familyName) != ERROR_SUCCESS) {
            familyName[0] = 0;
        }
    }
    return true;
}

static bool FinalPathOfHandle(HANDLE h, WCHAR* buf, int cap) {
    DWORD n = GetFinalPathNameByHandleW(h, buf, (DWORD)cap, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (n == 0 || n >= (DWORD)cap) {
        return false;
    }
    // \\?\C:\dir becomes C:\dir, \\?\UNC\server\share becomes \\server\share
    if (wcsncmp(buf, L"\\\\?\\UNC\\", 8) == 0) {
        memmove(buf + 2, buf + 8, (wcslen(buf + 8) + 1) * sizeof(WCHAR));
    } else if (wcsncmp(buf, L"\\\\?\\", 4) == 0) {
        memmove(buf, buf + 4, (wcslen(buf + 4) + 1) * sizeof(WCHAR));
    }
    return true;
}

bool GetFinalPath(const WCHAR* path, WCHAR* buf, int cap) {
    HANDLE h = CreateFileW(path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }
    bool ok = FinalPathOfHandle(h, buf, cap);
    CloseHandle(h);
    return ok;
}

static void RemoveLastPathPart(WCHAR* path) {
    WCHAR* sep = wcsrchr(path, L'\\');
    if (!sep) {
        return;
    }
    // C:\file becomes C:\, not C:
    if (sep == path + 2 && path[1] == L':') {
        sep++;
    }
    *sep = 0;
}

static void RemoveTrailingSlash(WCHAR* path) {
    size_t n = wcslen(path);
    if (n > 3 && path[n - 1] == L'\\') {
        path[n - 1] = 0;
    }
}

bool FindRedirectedWrites(const WCHAR* dir, WCHAR* storeDir, int storeDirCap) {
    WCHAR dirFinal[MAX_PATH * 4];
    if (!GetFinalPath(dir, dirFinal, ARRAYSIZE(dirFinal))) {
        return false;
    }
    WCHAR probe[MAX_PATH * 4];
    swprintf_s(probe, ARRAYSIZE(probe), L"%s\\SiporaPDF-%lu-%llu.tmp", dir, (unsigned long)GetCurrentProcessId(),
               (unsigned long long)GetTickCount64());
    DWORD attrs = FILE_ATTRIBUTE_TEMPORARY | FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_DELETE_ON_CLOSE;
    HANDLE h = CreateFileW(probe, GENERIC_WRITE, 0, nullptr, CREATE_NEW, attrs, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }
    WCHAR fileFinal[MAX_PATH * 4];
    bool ok = FinalPathOfHandle(h, fileFinal, ARRAYSIZE(fileFinal));
    CloseHandle(h);
    if (!ok) {
        return false;
    }
    RemoveLastPathPart(fileFinal);
    RemoveTrailingSlash(dirFinal);
    if (CompareStringOrdinal(fileFinal, -1, dirFinal, -1, TRUE) == CSTR_EQUAL) {
        return false;
    }
    if (storeDir && storeDirCap > 0) {
        wcsncpy_s(storeDir, (size_t)storeDirCap, fileFinal, _TRUNCATE);
    }
    return true;
}

// name of a kernel object shared by the original process (pid) and the process it started
static void RestartObjectName(WCHAR* buf, size_t cap, DWORD pid, const WCHAR* suffix) {
    swprintf_s(buf, cap, L"Local\\SiporaPDF-PackageRestart-%lu-%s", (unsigned long)pid, suffix);
}

// Waits for one of the handles like WaitForMultipleObjects(), dispatching this thread's messages meanwhile.
static DWORD WaitDispatching(DWORD n, const HANDLE* handles, DWORD timeoutMs) {
    ULONGLONG end = GetTickCount64() + timeoutMs;
    for (;;) {
        ULONGLONG now = GetTickCount64();
        if (now >= end) {
            return WAIT_TIMEOUT;
        }
        DWORD res = MsgWaitForMultipleObjects(n, handles, FALSE, (DWORD)(end - now), QS_ALLINPUT);
        if (res != WAIT_OBJECT_0 + n) {
            return res;
        }
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
}

template <typename T>
static void ReleaseCom(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}

// The IShellDispatch2 of the desktop window's view, which runs in the desktop shell's process.
static IShellDispatch2* GetDesktopShellDispatch() {
    IShellWindows* windows = nullptr;
    IDispatch* desktop = nullptr;
    IServiceProvider* services = nullptr;
    IShellBrowser* browser = nullptr;
    IShellView* view = nullptr;
    IDispatch* viewDispatch = nullptr;
    IShellFolderViewDual* folderView = nullptr;
    IDispatch* app = nullptr;
    IShellDispatch2* res = nullptr;

    HRESULT hr = CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&windows));
    if (SUCCEEDED(hr)) {
        VARIANT empty;
        VariantInit(&empty);
        long hwnd = 0;
        hr = windows->FindWindowSW(&empty, &empty, SWC_DESKTOP, &hwnd, SWFO_NEEDDISPATCH, &desktop);
        if (hr != S_OK || !desktop) {
            hr = E_FAIL;
        }
    }
    if (SUCCEEDED(hr)) {
        hr = desktop->QueryInterface(IID_PPV_ARGS(&services));
    }
    if (SUCCEEDED(hr)) {
        hr = services->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&browser));
    }
    if (SUCCEEDED(hr)) {
        hr = browser->QueryActiveShellView(&view);
    }
    if (SUCCEEDED(hr)) {
        hr = view->GetItemObject(SVGIO_BACKGROUND, IID_PPV_ARGS(&viewDispatch));
    }
    if (SUCCEEDED(hr)) {
        hr = viewDispatch->QueryInterface(IID_PPV_ARGS(&folderView));
    }
    if (SUCCEEDED(hr)) {
        hr = folderView->get_Application(&app);
    }
    if (SUCCEEDED(hr) && app) {
        app->QueryInterface(IID_PPV_ARGS(&res));
    }
    ReleaseCom(app);
    ReleaseCom(folderView);
    ReleaseCom(viewDispatch);
    ReleaseCom(view);
    ReleaseCom(browser);
    ReleaseCom(services);
    ReleaseCom(desktop);
    ReleaseCom(windows);
    return res;
}

static VARIANT StrVariant(const WCHAR* s) {
    VARIANT v;
    VariantInit(&v);
    v.vt = VT_BSTR;
    v.bstrVal = SysAllocString(s ? s : L"");
    return v;
}

// Asks the desktop shell to start exe. Returns false when it cannot be asked or reports a failure.
static bool ShellExecuteFromDesktop(const WCHAR* exe, const WCHAR* params, const WCHAR* dir, int showCmd) {
    HWND shellWindow = GetShellWindow();
    if (!shellWindow) {
        return false;
    }
    IShellDispatch2* shell = GetDesktopShellDispatch();
    if (!shell) {
        return false;
    }
    // the shell may bring the new process's window to the front, as when a file is opened from it
    DWORD shellPid = 0;
    GetWindowThreadProcessId(shellWindow, &shellPid);
    if (shellPid != 0) {
        AllowSetForegroundWindow(shellPid);
    }
    BSTR file = SysAllocString(exe);
    VARIANT args = StrVariant(params);
    VARIANT workDir = StrVariant(dir);
    VARIANT verb = StrVariant(L"open");
    VARIANT show;
    VariantInit(&show);
    show.vt = VT_I4;
    show.lVal = showCmd;
    HRESULT hr = shell->ShellExecute(file, args, workDir, verb, show);
    VariantClear(&verb);
    VariantClear(&workDir);
    VariantClear(&args);
    SysFreeString(file);
    shell->Release();
    return SUCCEEDED(hr);
}

PackageRestart RestartFromDesktopShell(const WCHAR* exe, const WCHAR* params, const WCHAR* dir, int showCmd) {
    DWORD pid = GetCurrentProcessId();
    WCHAR name[96];
    RestartObjectName(name, ARRAYSIZE(name), pid, L"taken");
    HANDLE taken = CreateEventW(nullptr, TRUE, FALSE, name);
    RestartObjectName(name, ARRAYSIZE(name), pid, L"declined");
    HANDLE declined = CreateEventW(nullptr, TRUE, FALSE, name);
    if (!taken || !declined) {
        if (taken) {
            CloseHandle(taken);
        }
        if (declined) {
            CloseHandle(declined);
        }
        return PackageRestart::NotStarted;
    }

    PackageRestart res = PackageRestart::NotStarted;
    if (ShellExecuteFromDesktop(exe, params, dir, showCmd)) {
        HANDLE answers[2] = {taken, declined};
        DWORD wait = WaitDispatching(2, answers, kAnswerTimeoutMs);
        if (wait == WAIT_OBJECT_0) {
            res = PackageRestart::TakenOver;
        } else if (wait == WAIT_OBJECT_0 + 1) {
            res = PackageRestart::Declined;
        } else {
            res = PackageRestart::NoAnswer;
        }
    }
    // once these are closed, a new process that starts late finds nobody waiting and carries on by itself
    CloseHandle(taken);
    CloseHandle(declined);

    if (res == PackageRestart::TakenOver) {
        RestartObjectName(name, ARRAYSIZE(name), pid, L"busy");
        HANDLE busy = OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, name);
        if (busy) {
            // released when the new process has handled its command line, or abandoned when it exits
            DWORD wait = WaitDispatching(1, &busy, kDoneTimeoutMs);
            if (wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED_0) {
                ReleaseMutex(busy);
            }
            CloseHandle(busy);
        }
    }
    return res;
}

bool PackageRestartAnswer(DWORD originalPid, bool takeOver) {
    WCHAR name[96];
    RestartObjectName(name, ARRAYSIZE(name), originalPid, takeOver ? L"taken" : L"declined");
    HANDLE answer = OpenEventW(EVENT_MODIFY_STATE, FALSE, name);
    if (!answer) {
        return false;
    }
    if (takeOver && !gRestartBusy) {
        RestartObjectName(name, ARRAYSIZE(name), originalPid, L"busy");
        gRestartBusy = CreateMutexW(nullptr, TRUE, name);
    }
    BOOL ok = SetEvent(answer);
    CloseHandle(answer);
    return ok != FALSE;
}

void PackageRestartDone() {
    if (!gRestartBusy) {
        return;
    }
    ReleaseMutex(gRestartBusy);
    CloseHandle(gRestartBusy);
    gRestartBusy = nullptr;
}
