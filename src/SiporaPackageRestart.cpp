/* SiporaPDF: restarting outside another app's package. License: GPLv3. */

#include "utils/BaseUtil.h"
#include "utils/FileUtil.h"
#include "utils/WinUtil.h"
#include "utils/Log.h"

#include <shlobj.h>

#include "Settings.h"
#include "DisplayMode.h"
#include "Flags.h"
#include "SiporaPackage.h"
#include "SiporaPackageRestart.h"

// the hidden switch given to the restarted process, followed by the original process id
static const WCHAR* kRestartedSwitch = L"-package-restarted";

// the longest command line CreateProcess() accepts, in characters
constexpr size_t kMaxCmdLineLen = 32767;

static size_t DirLenWithoutSlash(const char* dir) {
    size_t n = str::Len(dir);
    while (n > 0 && (dir[n - 1] == '\\' || dir[n - 1] == '/')) {
        n--;
    }
    return n;
}

bool IsPathInDir(const char* path, const char* dir) {
    if (str::IsEmpty(path) || str::IsEmpty(dir)) {
        return false;
    }
    size_t n = DirLenWithoutSlash(dir);
    if (n == 0 || !str::EqNI(path, dir, n)) {
        return false;
    }
    char c = path[n];
    return c == 0 || c == '\\' || c == '/';
}

const char* PackageRestartBlocker(const Flags& flags, const char* appDataDir, const char* const* redirectedDirs,
                                  int nRedirectedDirs) {
    if (flags.packageRestarted) {
        // started outside the package already: never restart twice
        return "restarted once already";
    }
    if (flags.install || flags.uninstall || flags.fastInstall || flags.runInstallNow || flags.justExtractFiles) {
        return "installer";
    }
    // the caller may wait for the process to finish or read its exit code
    if (flags.printerName || flags.printDialog) {
        return "printing";
    }
    if (flags.exitWhenDone) {
        return "-exit-when-done";
    }
    if (flags.dde) {
        return "-dde";
    }
    // the parent window belongs to the caller
    if (flags.hwndPluginParent || flags.pluginURL) {
        return "plugin mode";
    }
    if (flags.stressTestPath) {
        return "stress test";
    }
    if (flags.pathsToBenchmark.Size() > 0 || flags.exitImmediately || flags.testRenderPage || flags.testExtractPage ||
        flags.engineDump || flags.regress || flags.tester || flags.testApp || flags.showConsole ||
        flags.previewPipeName || flags.ifilterPipeName || flags.testPreviewPipePath) {
        return "developer mode";
    }
    // writes outside the redirected folders reach the real folder anyway
    if (appDataDir) {
        bool redirected = false;
        for (int i = 0; i < nRedirectedDirs && !redirected; i++) {
            redirected = IsPathInDir(appDataDir, redirectedDirs[i]);
        }
        if (!redirected) {
            return "-appdata outside AppData";
        }
    }
    return nullptr;
}

static bool IsCmdLineSpace(WCHAR c) {
    return c == L' ' || c == L'\t';
}

const WCHAR* SkipProgramName(const WCHAR* cmdLine) {
    if (!cmdLine || !*cmdLine || IsCmdLineSpace(*cmdLine)) {
        return nullptr;
    }
    const WCHAR* s = cmdLine;
    if (*s == L'"') {
        // the program name runs to the next quote, without escapes; the next argument starts right after it
        s++;
        const WCHAR* start = s;
        while (*s && *s != L'"') {
            s++;
        }
        if (s == start) {
            return nullptr;
        }
        if (*s == L'"') {
            s++;
        }
    } else {
        while (*s && !IsCmdLineSpace(*s)) {
            s++;
        }
    }
    while (IsCmdLineSpace(*s)) {
        s++;
    }
    return s;
}

TempWStr PackageRestartParamsTemp(const WCHAR* cmdLine, DWORD originalPid) {
    const WCHAR* args = SkipProgramName(cmdLine);
    if (!args) {
        return nullptr;
    }
    WCHAR pid[16];
    _snwprintf_s(pid, dimof(pid), _TRUNCATE, L" %lu ", (unsigned long)originalPid);
    return str::JoinTemp(kRestartedSwitch, pid, args);
}

bool AllNamedFilesExist(const StrVec& fileNames, bool (*exists)(const char* path)) {
    for (const char* name : fileNames) {
        if (exists(name)) {
            continue;
        }
        FileArgs* fileArgs = ParseFileArgs(name);
        bool ok = fileArgs && exists(fileArgs->cleanPath);
        delete fileArgs;
        if (!ok) {
            return false;
        }
    }
    return true;
}

static bool PathExists(const char* path) {
    return file::GetAttributes(path) != INVALID_FILE_ATTRIBUTES;
}

static TempStr GetLocalAppDataLowTemp() {
    WCHAR* dir = nullptr;
    TempStr res = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppDataLow, 0, nullptr, &dir)) && dir) {
        res = ToUtf8Temp(dir);
    }
    CoTaskMemFree(dir);
    return res;
}

static TempStr GetCurrentDirTemp() {
    WCHAR buf[MAX_PATH * 4];
    DWORD n = GetCurrentDirectoryW(dimof(buf), buf);
    if (n == 0 || n >= dimof(buf)) {
        return nullptr;
    }
    return ToUtf8Temp(buf);
}

static const char* RestartResultName(PackageRestart res) {
    switch (res) {
        case PackageRestart::NotStarted:
            return "the desktop shell could not start it";
        case PackageRestart::NoAnswer:
            return "the new process did not answer";
        case PackageRestart::Declined:
            return "the new process cannot see a named file";
        case PackageRestart::TakenOver:
            return "the new process took over";
    }
    return "?";
}

// the final path of path, in UTF-8, or nullptr
static TempStr FinalPathTemp(const char* path) {
    WCHAR buf[MAX_PATH * 4];
    if (!path || !GetFinalPath(ToWStrTemp(path), buf, dimof(buf))) {
        return nullptr;
    }
    return ToUtf8Temp(buf);
}

bool RestartOutsidePackageIfNeeded(const Flags& flags) {
    if (flags.packageRestarted) {
        bool takeOver = AllNamedFilesExist(flags.fileNames, PathExists);
        bool answered = PackageRestartAnswer(flags.packageRestartPid, takeOver);
        logf("RestartOutsidePackageIfNeeded: started by process %u, %s\n", (uint)flags.packageRestartPid,
             !answered ? "which is not waiting" : (takeOver ? "taking over" : "declining: a named file is missing"));
        return answered && !takeOver;
    }

    WCHAR family[256];
    bool hasIdentity = HasPackageIdentity(family, dimof(family));
    TempStr localDir = GetSpecialFolderTemp(CSIDL_LOCAL_APPDATA);
    WCHAR storeDir[MAX_PATH * 4];
    bool redirected = localDir && FindRedirectedWrites(ToWStrTemp(localDir), storeDir, dimof(storeDir));
    if (!hasIdentity && !redirected) {
        return false;
    }
    logf("RestartOutsidePackageIfNeeded: package identity: %s, new files in AppData go to: %s\n",
         hasIdentity ? ToUtf8Temp(family) : "none", redirected ? ToUtf8Temp(storeDir) : "AppData");

    const char* redirectedDirs[3] = {localDir, GetLocalAppDataLowTemp(), GetSpecialFolderTemp(CSIDL_APPDATA)};
    TempStr appDataDir = flags.appdataDir ? path::NormalizeTemp(flags.appdataDir) : nullptr;
    const char* reason = PackageRestartBlocker(flags, appDataDir, redirectedDirs, dimof(redirectedDirs));

    TempStr exePath = GetSelfExePathTemp();
    TempStr workDir = GetCurrentDirTemp();
    if (!reason && (!exePath || !workDir)) {
        reason = "cannot read the executable or working directory";
    }
    if (!reason && redirected) {
        // the desktop shell cannot see what exists only in the package's private store (the parent of storeDir)
        TempStr storeRoot = path::GetDirTemp(ToUtf8Temp(storeDir));
        if (IsPathInDir(FinalPathTemp(exePath), storeRoot)) {
            reason = "the executable is in the package's private store";
        } else if (IsPathInDir(FinalPathTemp(workDir), storeRoot)) {
            reason = "the working directory is in the package's private store";
        }
    }
    TempWStr params = nullptr;
    TempWStr exePathW = ToWStrTemp(exePath);
    if (!reason) {
        params = PackageRestartParamsTemp(GetCommandLineW(), GetCurrentProcessId());
        if (!params) {
            reason = "unusual command line";
        } else if (str::Len(exePathW) + str::Len(params) + 3 >= kMaxCmdLineLen) {
            reason = "command line too long";
        }
    }
    if (reason) {
        logf("RestartOutsidePackageIfNeeded: carrying on in place: %s\n", reason);
        return false;
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    GetStartupInfoW(&si);
    int showCmd = (si.dwFlags & STARTF_USESHOWWINDOW) ? si.wShowWindow : SW_SHOWNORMAL;
    if (showCmd == SW_SHOWDEFAULT) {
        showCmd = SW_SHOWNORMAL;
    }
    PackageRestart res = RestartFromDesktopShell(exePathW, params, ToWStrTemp(workDir), showCmd);
    logf("RestartOutsidePackageIfNeeded: restart through the desktop shell: %s\n", RestartResultName(res));
    return res == PackageRestart::TakenOver;
}
