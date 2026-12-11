/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */
#include "utils/BaseUtil.h"
#include "utils/FileUtil.h"
#include "utils/ScopedWin.h"
#include "utils/Timer.h"

#include "utils/WinUtil.h"
#include "utils/Dpi.h"
#include "utils/FrameTimeoutCalculator.h"
#include "utils/GdiPlusUtil.h"
#include "utils/ThreadUtil.h"

#include "wingui/UIModels.h"
#include "wingui/Layout.h"
#include "wingui/WinGui.h"

#include "Settings.h"
#include "SumatraConfig.h"
#include "Flags.h"
#include "Annotation.h"
#include "SumatraPDF.h"
#include "Installer.h"
#include "AppTools.h"
#include "Translations.h"
#include "Version.h"


#include "utils/Log.h"

static HBRUSH ghbrBackground = nullptr;
static HANDLE hThread = nullptr;
static bool success = false;
static Button* gButtonExit = nullptr;
static Button* gButtonUninstaller = nullptr;

static bool DeleteOwnedInstallFile(const char* path) {
    if (!IsSafeInstallFile(path)) {
        return false;
    }
    if (DeleteFileW(ToWStrTemp(path))) {
        return true;
    }
    return GetLastError() == ERROR_FILE_NOT_FOUND;
}

static void UninstallerThread() {
    ScopedOle ole;
    const char* dir = gCli->installDir;
    bool allUsers = gCli->allUsers;
    TempStr exe = path::JoinTemp(dir, kExeName);
    TempStr dll = path::JoinTemp(dir, SIPORA_INSTALL_PAYLOAD);

    AutoCloseHandle lock(AcquireSiporaSetupLock());
    if (!lock.IsValid()) {
        NotifyFailed("Another SiporaPDF setup operation is active.");
    } else if (!IsOwnedInstallDirectory(dir, allUsers) || !IsSafeInstallFile(exe) || !IsSafeInstallFile(dll)) {
        NotifyFailed("Could not verify ownership of the SiporaPDF installation.");
    } else if (!DeleteOwnedInstallFile(exe)) {
        NotifyFailed("Could not remove the installed files. Close SiporaPDF and try again.");
    } else if (!DeleteOwnedInstallFile(dll)) {
        if (!file::Copy(exe, GetSelfExePathTemp(), true)) {
            log("Could not restore the installed SiporaPDF executable after a failed uninstall.\n");
        }
        NotifyFailed("Could not remove the installed files. Close SiporaPDF and try again.");
    } else {
        HKEY hive = allUsers ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
        bool ok = RemoveAppShortcuts(allUsers, exe);
        ok &= RemoveInstallRegistryKeys(hive, exe);
        if (ok) {
            ok = RemoveUninstallerRegistryInfo(hive);
        }
        if (ok) {
            ok = DeleteOwnedInstallFile(path::JoinTemp(dir, SIPORA_INSTALL_MARKER));
        } else {
            // Keep the Windows Apps command usable for a retry after partial registry cleanup.
            if (!file::Copy(exe, GetSelfExePathTemp(), true)) {
                log("Could not restore the installed SiporaPDF executable after a failed uninstall.\n");
            }
        }
        if (ok) {
            // Windows removes the folder only if it is empty.
            RemoveDirectoryW(ToWStrTemp(dir));
        } else {
            NotifyFailed("Could not finish cleaning up the SiporaPDF installation.");
        }
        success = ok;
    }
    if (lock.IsValid()) {
        ReleaseMutex(lock);
    }
    if (!gCli->silent) {
        PostMessageW(gHwndFrame, WM_APP_INSTALLATION_FINISHED, 0, 0);
    }
}

static void OnButtonUninstall() {
    // disable the button during uninstallation
    gButtonUninstaller->SetIsEnabled(false);
    SetMsg(_TRA("Uninstallation in progress..."), COLOR_MSG_INSTALLATION);
    HwndRepaintNow(gHwndFrame);

    auto fn = MkFunc0Void(UninstallerThread);
    hThread = StartThread(fn, "UninstallerThread");
}

static void OnButtonExit() {
    SendMessageW(gHwndFrame, WM_CLOSE, 0, 0);
}

void OnUninstallationFinished() {
    auto isRtl = IsUIRtl();
    delete gButtonUninstaller;
    gButtonUninstaller = nullptr;
    gButtonExit = CreateDefaultButton(gHwndFrame, _TRA("Close"), isRtl);
    gButtonExit->onClick = MkFunc0Void(OnButtonExit);
    gMsgError = gFirstError;
    SetMsg(success ? "SiporaPDF has been uninstalled." : "SiporaPDF uninstallation failed.",
           success ? COLOR_MSG_OK : COLOR_MSG_FAILED);
    HwndRepaintNow(gHwndFrame);

    CloseHandle(hThread);
    hThread = nullptr;
}

static bool UninstallerOnWmCommand(WPARAM wp) {
    switch (LOWORD(wp)) {
        case IDCANCEL:
            OnButtonExit();
            break;

        default:
            return false;
    }
    return true;
}

#define kInstallerWindowClassName L"SUMATRA_PDF_INSTALLER_FRAME"

static void CreateUninstallerWindow() {
    TempStr title = str::DupTemp("SiporaPDF Uninstaller");
    int x = CW_USEDEFAULT;
    int y = CW_USEDEFAULT;
    int dx = GetInstallerWinDx();
    int dy = kInstallerWinDy;
    HMODULE h = GetModuleHandleW(nullptr);
    DWORD dwStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    auto winCls = kInstallerWindowClassName;
    gHwndFrame = CreateWindowW(winCls, ToWStrTemp(title), dwStyle, x, y, dx, dy, nullptr, nullptr, h, nullptr);

    DpiScale(gHwndFrame, dx, dy);
    HwndResizeClientSize(gHwndFrame, dx, dy);

    auto isRtl = IsUIRtl();
    gButtonUninstaller = CreateDefaultButton(gHwndFrame, "Uninstall SiporaPDF", isRtl);
    gButtonUninstaller->onClick = MkFunc0Void(OnButtonUninstall);
}

static void ShowUsage() {
    MsgBox(nullptr, SIPORA_EXE_NAME " -uninstall [-silent] [-all-users]", "SiporaPDF Uninstaller Usage",
           MB_OK | MB_ICONINFORMATION);
}

static LRESULT CALLBACK WndProcUninstallerFrame(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    bool handled;

    LRESULT res = 0;
    res = TryReflectMessages(hwnd, msg, wp, lp);
    if (res != 0) {
        return res;
    }

    switch (msg) {
        case WM_CTLCOLORSTATIC: {
            if (ghbrBackground == nullptr) {
                ghbrBackground = CreateSolidBrush(RGB(0xff, 0xf2, 0));
            }
            HDC hdc = (HDC)wp;
            SetTextColor(hdc, RGB(0, 0, 0));
            SetBkMode(hdc, TRANSPARENT);
            return (LRESULT)ghbrBackground;
        }

        case WM_CLOSE:
            if (hThread) {
                return 0;
            }
            return DefWindowProc(hwnd, msg, wp, lp);

        case WM_DESTROY:
            PostQuitMessage(0);
            break;

        case WM_ERASEBKGND:
            return TRUE;

        case WM_PAINT:
            OnPaintFrame(hwnd, false);
            break;

        case WM_COMMAND: {
            handled = UninstallerOnWmCommand(wp);
            if (!handled) {
                return DefWindowProc(hwnd, msg, wp, lp);
            }
            break;
        }

        case WM_APP_INSTALLATION_FINISHED: {
            OnUninstallationFinished();
            if (gButtonExit) {
                HwndSetFocus(gButtonExit->hwnd);
            }
            SetForegroundWindow(hwnd);
            break;
        }

        default:
            return DefWindowProc(hwnd, msg, wp, lp);
    }

    return 0;
}

static bool RegisterWinClass() {
    WNDCLASSEX wcex{};

    FillWndClassEx(wcex, kInstallerWindowClassName, WndProcUninstallerFrame);
    auto h = GetModuleHandle(nullptr);
    WCHAR* iconName = MAKEINTRESOURCEW(GetAppIconID());
    wcex.hIcon = LoadIconW(h, iconName);

    ATOM atom = RegisterClassExW(&wcex);
    ReportIf(!atom);
    return atom != 0;
}

static bool InstanceInit() {
    CreateUninstallerWindow();
    if (!gHwndFrame) {
        return FALSE;
    }

    SetDefaultMsg();

    CenterDialog(gHwndFrame);
    ShowWindow(gHwndFrame, SW_SHOW);
    SetForegroundWindow(gHwndFrame);

    return TRUE;
}

// inspired by http://engineering.imvu.com/2010/11/24/how-to-write-an-interactive-60-hz-desktop-application/
static int RunApp() {
    MSG msg;
    FrameTimeoutCalculator ftc(60);
    for (;;) {
        const DWORD timeout = ftc.GetTimeoutInMilliseconds();
        DWORD res = WAIT_TIMEOUT;
        if (timeout > 0) {
            res = MsgWaitForMultipleObjects(0, nullptr, TRUE, timeout, QS_ALLINPUT);
        }
        if (res == WAIT_TIMEOUT) {
            AnimStep();
            ftc.Step();
        }

        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                return (int)msg.wParam;
            }
            if (!IsDialogMessage(gHwndFrame, &msg)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
        }

    }
}

static int ReportUninstallFailure(const char* message) {
    logf("%s\n", message);
    if (!gCli->silent) {
        MsgBox(nullptr, message, "SiporaPDF uninstallation failed", MB_ICONEXCLAMATION | MB_OK);
    }
    return 1;
}

static TempStr GetUninstallArgsTemp(bool useTarget) {
    return str::FormatTemp("-uninstall%s%s%s%s%s%s", gCli->allUsers ? " -all-users" : "",
                           gCli->silent ? " -silent" : "", gCli->log ? " -log" : "",
                           useTarget ? " -d \"" : "", useTarget ? gCli->installDir : "", useTarget ? "\"" : "");
}

static int StartTemporaryUninstaller() {
    TempStr ownPath = GetSelfExePathTemp();
    if (gCli->allUsers && !IsProcessRunningElevated()) {
        if (LaunchElevated(ownPath, GetUninstallArgsTemp(false))) {
            return 0;
        }
        return ReportUninstallFailure("Could not start the SiporaPDF uninstaller with administrator access.");
    }
    TempStr dir = CreateSiporaUninstallerTempDir();
    if (!dir) {
        return ReportUninstallFailure("Could not create a temporary folder for the SiporaPDF uninstaller.");
    }
    TempStr copy = path::JoinTemp(dir, SIPORA_UNINSTALLER_FILE);
    HANDLE worker = nullptr;
    if (file::Copy(copy, ownPath, true)) {
        TempStr command = str::FormatTemp("\"%s\" %s", copy, GetUninstallArgsTemp(true));
        worker = LaunchProcessInDir(command, dir);
    }
    if (worker) {
        CloseHandle(worker);
        return 0;
    }
    DeleteFileW(ToWStrTemp(copy));
    RemoveDirectoryW(ToWStrTemp(dir));
    return ReportUninstallFailure("Could not start the temporary SiporaPDF uninstaller.");
}

static bool ScheduleTempCopyDeletion() {
    TempStr exe = GetSelfExePathTemp();
    TempStr dir = GetSelfExeDirTemp();
    if (IsProcessRunningElevated()) {
        // Request deletion in this order so Windows can remove the empty folder.
        return MoveFileExW(ToWStrTemp(exe), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT) &&
               MoveFileExW(ToWStrTemp(dir), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
    }

    // Delayed MoveFileEx requires elevation. A per-user cleanup script uses
    // only its own directory and the fixed worker filename.
    static const char script[] =
        "var fs = new ActiveXObject(\"Scripting.FileSystemObject\");\r\n"
        "var dir = fs.GetParentFolderName(WScript.ScriptFullName);\r\n"
        "var exe = fs.BuildPath(dir, \"" SIPORA_UNINSTALLER_FILE "\");\r\n"
        "for (var retry = 0; retry < 40 && fs.FileExists(exe); retry++) {\r\n"
        "    try { fs.DeleteFile(exe, true); } catch (err) { WScript.Sleep(250); }\r\n"
        "}\r\n"
        "fs.DeleteFile(WScript.ScriptFullName, true);\r\n"
        "var folder = fs.GetFolder(dir);\r\n"
        "if (folder.Files.Count == 0 && folder.SubFolders.Count == 0) folder.Delete();\r\n";
    WCHAR sysDir[MAX_PATH]{};
    UINT n = GetSystemDirectoryW(sysDir, dimof(sysDir));
    if (!n || n >= dimof(sysDir)) {
        return false;
    }
    TempStr system = ToUtf8Temp(sysDir);
    TempStr host = path::JoinTemp(system, "cscript.exe");
    TempStr scriptPath = path::JoinTemp(dir, "cleanup.js");
    if (!file::WriteFile(scriptPath, ByteSlice(script))) {
        return false;
    }
    TempStr command = str::FormatTemp("\"%s\" //B //NoLogo //E:JScript \"%s\"", host, scriptPath);
    AutoCloseHandle process(LaunchProcessInDir(command, system, CREATE_NO_WINDOW));
    if (!process.IsValid()) {
        file::Delete(scriptPath);
        return false;
    }
    return true;
}

int RunUninstaller() {
    trans::SetCurrentLangByCode(trans::DetectUserLang());
    if (gCli->showHelp) {
        ShowUsage();
        return 0;
    }
    TempStr ownPath = GetSelfExePathTemp();
    TempStr ownDir = GetSelfExeDirTemp();
    TempStr name = path::GetBaseNameTemp(ownPath);
    bool temporary = str::EqI(name, SIPORA_UNINSTALLER_FILE) && gCli->installDir &&
                     IsSiporaUninstallerTempDir(ownDir);
    if (!temporary && !str::EqI(name, kExeName)) {
        return ReportUninstallFailure("Run the uninstaller from the installed SiporaPDF executable.");
    }
    defer {
        if (temporary && !ScheduleTempCopyDeletion()) {
            log("Could not schedule removal of the temporary SiporaPDF uninstaller.\n");
        }
    };
    if (!temporary && !gCli->allUsers && IsOwnedInstallDirectory(ownDir, true)) {
        gCli->allUsers = true;
    }
    const char* dir = temporary ? gCli->installDir : ownDir;
    if (!IsOwnedInstallDirectory(dir, gCli->allUsers)) {
        return ReportUninstallFailure("Could not verify ownership of the SiporaPDF installation.");
    }
    if (!temporary) {
        str::ReplaceWithCopy(&gCli->installDir, dir);
        return StartTemporaryUninstaller();
    }
    if (gCli->allUsers && !IsProcessRunningElevated()) {
        return ReportUninstallFailure("Administrator access is required to uninstall SiporaPDF for all users.");
    }
    const char* logPath = gCli->log ? GetInstallerLogPath() : nullptr;
    if (logPath) {
        StartLogToFile(logPath, true);
    }
    gDefaultMsg = "Are you sure you want to uninstall SiporaPDF?";
    DWORD parentPid = 0;
    TempStr parentPath = GetParentProcessPath(&parentPid);
    if (parentPid && str::EqI(parentPath, path::JoinTemp(dir, kExeName))) {
        AutoCloseHandle parent(OpenProcess(SYNCHRONIZE, FALSE, parentPid));
        if (parent.IsValid()) {
            WaitForSingleObject(parent, 3000);
        }
    }
    if (gCli->silent) {
        UninstallerThread();
    } else if (RegisterWinClass() && InstanceInit()) {
        RunApp();
        LaunchFileIfExists(logPath);
    }
    return success ? 0 : 1;
}
