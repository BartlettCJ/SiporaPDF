/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "utils/BaseUtil.h"
#include "utils/ScopedWin.h"
#include "utils/WinDynCalls.h"
#include "utils/FileUtil.h"
#include "utils/Dpi.h"
#include "utils/FrameTimeoutCalculator.h"
#include "utils/WinUtil.h"
#include "utils/Timer.h"
#include "utils/CmdLineArgsIter.h"
#include "utils/GdiPlusUtil.h"
#include "utils/ByteOrderDecoder.h"
#include "utils/LzmaSimpleArchive.h"
#include "utils/ThreadUtil.h"

#include "wingui/UIModels.h"
#include "wingui/Layout.h"
#include "wingui/WinGui.h"

#include "resource.h"
#include "Settings.h"
#include "AppSettings.h"
#include "Flags.h"
#include "Version.h"
#include "Annotation.h"
#include "SumatraPDF.h"
#include "AppTools.h"
#include "Installer.h"
#include "SiporaInstall.h"
#include "SiporaInstallerArt.h"
#include "SumatraConfig.h"
#include "Translations.h"

#include "utils/Log.h"

constexpr int kInstallerWinMargin = 8;

struct InstallerWnd;

static InstallerWnd* gWnd = nullptr;
static lzma::SimpleArchive gArchive{};
static bool gInstallStarted = false; // a bit of a hack
static bool gInstallFailed = false;

Flags gCliNew;

struct InstallerWnd {
    HWND hwnd = nullptr;

    HBRUSH hbrBackground = nullptr;
    Button* btnOptions = nullptr;
    Button* btnRunSumatra = nullptr;
    Static* staticInstDir = nullptr;
    Edit* editInstallationDir = nullptr;
    Button* btnBrowseDir = nullptr;
    Checkbox* checkboxForAllUsers = nullptr;
    int currProgress = 0;
    Progress* progressBar = nullptr;
    Button* btnExit = nullptr;
    Button* btnInstall = nullptr;

    bool showOptions = false;
    HANDLE hThread = nullptr;
};

static void ProgressStep() {
    if (!gWnd) {
        // when extracting with -x we don't create window
        return;
    }
    gWnd->currProgress++;
    if (gWnd->progressBar) {
        // possibly dangerous as is called on a thread
        gWnd->progressBar->SetCurrent(gWnd->currProgress);
    }
}

static Checkbox* CreateCheckbox(HWND hwndParent, const char* s, bool isChecked) {
    Checkbox::CreateArgs args;
    args.parent = hwndParent;
    args.text = s;
    args.initialState = isChecked ? Checkbox::State::Checked : Checkbox::State::Unchecked;
    args.isRtl = IsUIRtl();

    Checkbox* w = new Checkbox();
    w->Create(args);
    return w;
}

static bool ExtractInstallerFiles(lzma::SimpleArchive* archive, const char* destDir) {
    logf("ExtractFiles(): dir '%s'\n", destDir);
    lzma::FileInfo* fi;
    u8* uncompressed;

    int nFiles = archive->filesCount;

    for (int i = 0; i < nFiles; i++) {
        fi = &archive->files[i];
        uncompressed = lzma::GetFileDataByIdx(archive, i, nullptr);

        if (!uncompressed) {
            NotifyFailed(
                _TRA("The installer has been corrupted. Please download it again.\nSorry for the inconvenience!"));
            return false;
        }
        TempStr filePath = path::JoinTemp(destDir, fi->name);

        ByteSlice d = {uncompressed, fi->uncompressedSize};
        bool ok = file::WriteFile(filePath, d);
        free(uncompressed);

        if (!ok) {
            TempStr msg = str::FormatTemp(_TRA("Couldn't write %s to disk"), filePath);
            NotifyFailed(msg);
            return false;
        }
        logf("  extracted '%s'\n", filePath);
        ProgressStep();
    }

    return true;
}

static bool CopySelfToDir(const char* destDir) {
    logf("CopySelfToDir(%s)\n", destDir);
    TempStr exePath = GetSelfExePathTemp();
    TempStr dstPath = path::JoinTemp(destDir, kExeName);
    bool failIfExists = false;
    bool ok = file::Copy(dstPath, exePath, failIfExists);
    // strip zone identifier (if exists) to avoid windows
    // complaining when launching the file
    // https://github.com/sumatrapdfreader/sumatrapdf/issues/1782
    if (!ok) {
        logf("  failed to copy '%s' to dir '%s'\n", exePath, destDir);
        return false;
    }
    file::DeleteZoneIdentifier(dstPath);
    logf("  copied '%s' to dir '%s'\n", exePath, destDir);
    return true;
}

static TempStr ReadInstalledShortcutTarget(const char* path) {
    ScopedComPtr<IShellLinkW> link;
    if (!link.Create(CLSID_ShellLink)) {
        return nullptr;
    }
    ScopedComQIPtr<IPersistFile> file(link);
    if (!file || FAILED(file->Load(ToWStrTemp(path), STGM_READ))) {
        return nullptr;
    }
    WCHAR target[MAX_PATH]{};
    if (link->GetPath(target, dimof(target), nullptr, SLGP_RAWPATH) != S_OK) {
        return nullptr;
    }
    return ToUtf8Temp(target);
}

static bool CreateAppShortcut(int csidl, const char* installedExePath) {
    char* shortcutPath = GetShortcutPathTemp(csidl);
    if (!shortcutPath) {
        log("CreateAppShortcut() failed\n");
        return false;
    }
    logf("CreateAppShortcut(csidl=%d), path=%s\n", csidl, shortcutPath);
    if (!IsSafeInstallFile(shortcutPath) ||
        (file::Exists(shortcutPath) && !str::EqI(ReadInstalledShortcutTarget(shortcutPath), installedExePath))) {
        NotifyFailed(_TRA("A shortcut with the SiporaPDF name already points to a different application."));
        return false;
    }
    return CreateShortcut(shortcutPath, installedExePath);
}

// https://docs.microsoft.com/en-us/windows/win32/shell/csidl
// CSIDL_COMMON_DESKTOPDIRECTORY - files and folders on desktop for all users. C:\Documents and Settings\All
// Users\Desktop
// CSIDL_COMMON_STARTMENU - Start menu for all users, C:\Documents and Settings\All Users\Start Menu
// CSIDL_DESKTOP - virtual folder, desktop for current user
// CSIDL_STARTMENU - Start menu for current user. Settings\username\Start Menu
static int shortcutDirs[] = {CSIDL_COMMON_DESKTOPDIRECTORY, CSIDL_COMMON_STARTMENU, CSIDL_DESKTOP, CSIDL_STARTMENU};

static void CreateAppShortcuts(bool forAllUsers, const char* installedExePath) {
    logf("CreateAppShortcuts(forAllUsers=%d)\n", (int)forAllUsers);
    size_t start = forAllUsers ? 0 : 2;
    size_t end = forAllUsers ? 2 : dimof(shortcutDirs);
    for (size_t i = start; i < end; i++) {
        int csidl = shortcutDirs[i];
        CreateAppShortcut(csidl, installedExePath);
    }
}

bool RemoveAppShortcuts(bool allUsers, const char* installedExePath) {
    size_t start = allUsers ? 0 : 2;
    bool ok = true;
    for (size_t i = start; i < start + 2; i++) {
        TempStr shortcut = GetShortcutPathTemp(shortcutDirs[i]);
        TempStr target = shortcut && IsSafeInstallFile(shortcut) ? ReadInstalledShortcutTarget(shortcut) : nullptr;
        if (str::EqI(target, installedExePath)) {
            ok &= file::Delete(shortcut);
        }
    }
    return ok;
}

static void InstallerThread(Flags* cli) {
    ScopedOle ole;
    gInstallFailed = true;
    TempStr dir = NormalizeSiporaInstallDirTemp(cli->installDir);
    bool allUsers = cli->allUsers;
    HKEY key = allUsers ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;

    AutoCloseHandle lock(AcquireSiporaSetupLock());
    if (!lock.IsValid()) {
        NotifyFailed(_TRA("Another SiporaPDF setup operation is active."));
    } else if (!PrepareInstallDirectory(dir, allUsers)) {
        NotifyFailed(_TRA("Choose an empty folder or the existing SiporaPDF installation for this scope."));
    } else if (ExtractInstallerFiles(dir)) {
        TempStr installedExePath = path::JoinTemp(dir, kExeName);
        bool ok = WriteUninstallerRegistryInfo(key, allUsers, dir);
        if (ok) {
            CreateAppShortcuts(allUsers, installedExePath);
            ok = WriteExtendedFileExtensionInfo(key, installedExePath);
        }
        gInstallFailed = !ok;
        if (!ok) {
            NotifyFailed(_TRA("Failed to register the SiporaPDF installation. Retry setup in the same folder."));
        }
    }

    if (lock.IsValid()) {
        ReleaseMutex(lock);
    }
    ProgressStep();
    log("Installer thread finished\n");
    if (gWnd && gWnd->hwnd) {
        if (!gCli->silent) {
            Sleep(500); // allow a glimpse of the completed progress bar before hiding it
            PostMessageW(gWnd->hwnd, WM_APP_INSTALLATION_FINISHED, 0, 0);
        }
    }
}

static bool RestartElevatedForAllUsers(Flags* cli) {
    char* exePath = GetSelfExePathTemp();
    const char* cmdLine = "-run-install-now";
    bool allUsersChecked = gWnd && gWnd->checkboxForAllUsers && gWnd->checkboxForAllUsers->IsChecked();
    bool allUsers = cli->allUsers || allUsersChecked;
    logf("RestartElevatedForAllUsers: cli->allUsers: %d, allUsersChecked: %d, allUsers: %d\n", (int)cli->allUsers,
         (int)allUsersChecked, (int)allUsers);
    if (allUsers) {
        cmdLine = str::JoinTemp(cmdLine, " -all-users");
    }
    if (cli->silent) {
        cmdLine = str::JoinTemp(cmdLine, " -silent");
    }
    if (cli->fastInstall) {
        cmdLine = str::JoinTemp(cmdLine, " -fast-install");
    }
    if (cli->log) {
        cmdLine = str::JoinTemp(cmdLine, " -log");
    }
    char* dir = cli->installDir;
    cmdLine = str::JoinTemp(cmdLine, " -install-dir \"", dir);
    cmdLine = str::JoinTemp(cmdLine, "\"");
    logf("LaunchElevated('%s', '%s')\n", exePath, cmdLine);
    bool ok = LaunchElevated(exePath, cmdLine);
    if (!ok) {
        logf("LaunchElevated('%s', '%s') failed!\n", exePath, cmdLine);
        LogLastError();
    } else {
        logf("LaunchElevated() ok!\n");
    }
    return ok;
}

// in pre-release the window is wider to accommodate bigger version number
// TODO: instead of changing size of the window, change how we draw version number
int GetInstallerWinDx() {
    if (gIsPreReleaseBuild) {
        return 492;
    }
    return 420;
}

static void StartInstallation(InstallerWnd* wnd) {
    gInstallStarted = true;

    // create a progress bar in place of the Options button
    int dx = DpiScale(wnd->hwnd, GetInstallerWinDx() / 2);
    Rect rc(0, 0, dx, gButtonDy);
    rc = MapRectToWindow(rc, wnd->btnOptions->hwnd, wnd->hwnd);

    int nInstallationSteps = gArchive.filesCount;
    nInstallationSteps++; // for copying files to installation dir
    nInstallationSteps++; // for writing registry entries
    nInstallationSteps++; // to show progress at the beginning

    Progress::CreateArgs args;
    args.initialMax = nInstallationSteps;
    args.parent = wnd->hwnd;
    args.isRtl = IsUIRtl();

    wnd->progressBar = new Progress();
    wnd->progressBar->Create(args);
    RECT prc = {rc.x, rc.y, rc.x + rc.dx, rc.y + rc.dy};
    wnd->progressBar->SetBounds(prc);
    // first one to show progress quickly
    ProgressStep();

    // disable the install button and remove all the installation options
    DeleteWnd(&wnd->staticInstDir);
    DeleteWnd(&wnd->editInstallationDir);
    DeleteWnd(&wnd->btnBrowseDir);
    DeleteWnd(&wnd->checkboxForAllUsers);
    DeleteWnd(&wnd->btnOptions);

    SetMsg(_TRA("Installation in progress..."), COLOR_MSG_INSTALLATION);
    HwndRepaintNow(wnd->hwnd);

    auto fn = MkFunc0(InstallerThread, &gCliNew);
    wnd->hThread = StartThread(fn, "InstallerThread");
}

static void OnButtonOptions(InstallerWnd* wnd);

static TempStr GetInstalledExePathTemp(Flags* cli) {
    TempStr dir = cli->installDir;
    return path::JoinTemp(dir, kExeName);
}

static void OnButtonInstall(InstallerWnd* wnd) {
    // gInstallStarted is set in StartInstallation because we might not proceed here
    if (gInstallStarted) {
        // I've seen crashes where somehow "Install" button was pressed twice
        logf("OnButtonInstall: called but gInstallStarted is %d\n", (int)gInstallStarted);
        // ReportIfFast(gInstallStarted);
        return;
    }

    Flags* cli = &gCliNew;
    if (wnd->showOptions) {
        // hide and disable "Options" button during installation
        OnButtonOptions(wnd);
    }
    wnd->btnInstall->SetIsEnabled(false);

    char* userInstallDir = HwndGetTextTemp(wnd->editInstallationDir->hwnd);
    if (!str::IsEmpty(userInstallDir)) {
        str::ReplaceWithCopy(&cli->installDir, userInstallDir);
    }

    cli->allUsers = wnd->checkboxForAllUsers->IsChecked();
    bool needsElevation = cli->allUsers;
    if (needsElevation && !IsProcessRunningElevated()) {
        if (RestartElevatedForAllUsers(cli)) {
            ::ExitProcess(0);
        }
        SetMsg(_TRA("Installing for all users needs administrator permission. To install just for you, open Options "
                    "and untick Install for all users."),
               COLOR_MSG_FAILED);
        HwndRepaintNow(gHwndFrame);
        wnd->btnInstall->SetIsEnabled(true);
        return;
    }
    StartInstallation(wnd);
}

static void OnButtonExit() {
    if (gWnd) {
        SendMessageW(gWnd->hwnd, WM_CLOSE, 0, 0);
    } else {
        log("OnButtonExit: gWnd is null\n");
    }
}

static void StartSumatra() {
    TempStr exePath = GetInstalledExePathTemp(&gCliNew);
    RunNonElevated(exePath);
}

static void OnButtonStartSumatra() {
    StartSumatra();
    OnButtonExit();
}

static void OnInstallationFinished(Flags* cli) {
    logf("OnInstallationFinished: cli->fastInstall: %d\n", (int)cli->fastInstall);

    if (gWnd->btnRunSumatra) {
        HwndSetFocus(gWnd->btnRunSumatra->hwnd);
    }
    if (gWnd->btnExit) {
        HwndSetFocus(gWnd->btnExit->hwnd);
    }
    SetForegroundWindow(gWnd->hwnd);

    DeleteWnd(&gWnd->btnInstall);
    DeleteWnd(&gWnd->progressBar);
    auto isRtl = IsUIRtl();
    if (gInstallFailed) {
        gWnd->btnExit = CreateDefaultButton(gWnd->hwnd, _TRA("Close"), isRtl);
        gWnd->btnExit->onClick = MkFunc0Void(OnButtonExit);
        SetMsg(_TRA("Installation failed!"), COLOR_MSG_FAILED);
    } else {
        gWnd->btnRunSumatra = CreateDefaultButton(gWnd->hwnd, _TRA("Start SiporaPDF"), isRtl);
        gWnd->btnRunSumatra->onClick = MkFunc0Void(OnButtonStartSumatra);
        SetMsg(_TRA("Thank you! SiporaPDF has been installed."), COLOR_MSG_OK);
    }
    gMsgError = gFirstError;
    HwndRepaintNow(gWnd->hwnd);

    CloseHandle(gWnd->hThread);
    gWnd->hThread = nullptr;

    if (cli->fastInstall && !gInstallFailed) {
        StartSumatra();
        ::ExitProcess(0);
    }
}

static void ShowAndEnable(Wnd* w, bool enable) {
    if (w) {
        ShowWindow(w->hwnd, enable ? SW_SHOW : SW_HIDE);
        w->SetIsEnabled(enable);
    }
}

static Size SetButtonTextAndResize(Button* b, const char* s) {
    b->SetText(s);
    Size size = b->GetIdealSize();
    uint flags = SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED;
    SetWindowPos(b->hwnd, nullptr, 0, 0, size.dx, size.dy, flags);
    return size;
}

static TempStr GetDefaultInstallationDirTemp(bool allUsers) {
    TempStr registered = GetRegisteredInstallDirTemp(allUsers);
    return registered ? registered : GetDefaultSiporaInstallDirTemp(allUsers);
}

static void SetInstallButtonElevationState() {
    bool forAllUsers = gWnd->checkboxForAllUsers->IsChecked();
    bool mustElevate = forAllUsers;
    Button_SetElevationRequiredState(gWnd->btnInstall->hwnd, mustElevate);
}

static void ForAllUsersStateChanged() {
    Flags* cli = &gCliNew;
    bool forAllUsers = gWnd->checkboxForAllUsers->IsChecked();
    logf("ForAllUsersStateChanged() to %d\n", (int)forAllUsers);
    SetInstallButtonElevationState();
    cli->allUsers = forAllUsers;
    auto dir = GetDefaultInstallationDirTemp(cli->allUsers);
    str::ReplacePtr(&cli->installDir, str::Dup(dir));
    gWnd->editInstallationDir->SetText(cli->installDir);
    logf("ForAllUsersStateChanged: cli->allUsers: %d, cli->installDir: '%s', forAllUsers: %d\n", (int)cli->allUsers,
         cli->installDir),
        (int)forAllUsers;
}

static void UpdateUIForOptionsState(InstallerWnd* wnd) {
    bool showOpts = wnd->showOptions;

    ShowAndEnable(wnd->staticInstDir, showOpts);
    ShowAndEnable(wnd->editInstallationDir, showOpts);
    ShowAndEnable(wnd->btnBrowseDir, showOpts);

    ShowAndEnable(wnd->checkboxForAllUsers, showOpts);

    auto btnOptions = wnd->btnOptions;
    //[ ACCESSKEY_GROUP Installer
    //[ ACCESSKEY_ALTERNATIVE // ideally, the same access key is used for both
    auto s = _TRA("&Options");
    if (showOpts) {
        //| ACCESSKEY_ALTERNATIVE
        s = _TRA("Hide &Options");
    }
    SetButtonTextAndResize(btnOptions, s);
    //] ACCESSKEY_ALTERNATIVE
    //] ACCESSKEY_GROUP Installer

    HwndRepaintNow(wnd->hwnd);
    HwndSetFocus(btnOptions->hwnd);
}

static void OnButtonOptions(InstallerWnd* wnd) {
    // toggle options ui
    wnd->showOptions = !wnd->showOptions;
    UpdateUIForOptionsState(wnd);
}

static int CALLBACK BrowseCallbackProc(HWND hwnd, UINT msg, LPARAM lp, LPARAM lpData) {
    switch (msg) {
        case BFFM_INITIALIZED:
            if (!str::IsEmpty((WCHAR*)lpData)) {
                SendMessageW(hwnd, BFFM_SETSELECTION, TRUE, lpData);
            }
            break;

        // disable the OK button for non-filesystem and inaccessible folders (and shortcuts to folders)
        case BFFM_SELCHANGED: {
            WCHAR path[MAX_PATH];
            if (SHGetPathFromIDList((LPITEMIDLIST)lp, path) && dir::Exists(path)) {
                SHFILEINFO sfi{};
                SHGetFileInfo((LPCWSTR)lp, 0, &sfi, sizeof(sfi), SHGFI_PIDL | SHGFI_ATTRIBUTES);
                if (!(sfi.dwAttributes & SFGAO_LINK)) {
                    break;
                }
            }
            EnableWindow(GetDlgItem(hwnd, IDOK), FALSE);
        } break;
    }

    return 0;
}

static TempStr BrowseForFolderTemp(HWND hwnd, const char* initialFolderA, const char* caption) {
    WCHAR* initialFolder = ToWStrTemp(initialFolderA);
    BROWSEINFO bi{};
    bi.hwndOwner = hwnd;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    bi.lpszTitle = ToWStrTemp(caption);
    bi.lpfn = BrowseCallbackProc;
    bi.lParam = (LPARAM)initialFolder;

    LPITEMIDLIST pidlFolder = SHBrowseForFolder(&bi);
    if (!pidlFolder) {
        return {};
    }
    WCHAR buf[MAX_PATH];
    BOOL ok = SHGetPathFromIDListW(pidlFolder, buf);
    if (!ok) {
        return {};
    }
    IMalloc* pMalloc = nullptr;
    HRESULT hr = SHGetMalloc(&pMalloc);
    if (SUCCEEDED(hr) && pMalloc) {
        pMalloc->Free(pidlFolder);
        pMalloc->Release();
    }
    return ToUtf8Temp(buf);
}

static void OnButtonBrowse(InstallerWnd* wnd) {
    auto editDir = wnd->editInstallationDir;
    char* installDir = HwndGetTextTemp(editDir->hwnd);

    // strip a trailing "\SiporaPDF" if that directory doesn't exist (yet)
    if (!dir::Exists(installDir)) {
        installDir = path::GetDirTemp(installDir);
    }

    auto caption = _TRA("Select the folder where SiporaPDF should be installed:");
    char* installPath = BrowseForFolderTemp(wnd->hwnd, installDir, caption);
    if (!installPath) {
        HwndSetFocus(wnd->btnBrowseDir->hwnd);
        return;
    }

    // force paths that aren't entered manually to end in ...\SiporaPDF
    // to prevent unintended installations into e.g. %ProgramFiles% itself
    char* end = str::JoinTemp("\\", kAppName);
    if (!str::EndsWithI(installPath, end)) {
        installPath = path::JoinTemp(installPath, kAppName);
    }
    editDir->SetText(installPath);
    editDir->SetSelection(0, -1);
    HwndSetFocus(editDir->hwnd);
}

static bool InstallerOnWmCommand(WPARAM wp) {
    switch (LOWORD(wp)) {
        case IDCANCEL:
            OnButtonExit();
            break;

        default:
            return false;
    }
    return true;
}

static void SetTabOrder(HWND* hwnds, int nHwnds) {
    for (int i = 0; i < nHwnds; i++) {
        HWND hNew = hwnds[i];
        HWND hOld = hwnds[(i + 1) % nHwnds];
        SetWindowPos(hOld, hNew, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    }
}

//[ ACCESSKEY_GROUP Installer
static void CreateInstallerWindowControls(InstallerWnd* wnd, Flags* cli) {
    bool showOptions = false;

    HWND hwnd = wnd->hwnd;
    int margin = DpiScale(hwnd, kInstallerWinMargin);
    bool isRtl = IsUIRtl();

    wnd->btnInstall = CreateDefaultButton(hwnd, _TRA("Install SiporaPDF"), isRtl);
    auto b = wnd->btnInstall;
    b->onClick = MkFunc0(OnButtonInstall, wnd);
    {
        // button position: bottom-right
        HWND parent = ::GetParent(b->hwnd);
        Rect r = ClientRect(parent);
        Size size = b->GetIdealSize();
        int x = r.dx - size.dx - margin;
        int y = r.dy - size.dy - margin;
        b->SetBounds({x, y, size.dx, size.dy});
    }

    Rect r = ClientRect(hwnd);
    wnd->btnOptions = CreateDefaultButton(hwnd, _TRA("&Options"), isRtl);
    b = wnd->btnOptions;
    b->onClick = MkFunc0(OnButtonOptions, wnd);
    int x = margin;
    int y;
    {
        auto size = b->GetIdealSize();
        y = r.dy - size.dy - margin;
        b->SetBounds({x, y, size.dx, size.dy});
        gButtonDy = size.dy;
        gBottomPartDy = gButtonDy + (margin * 2);
    }

    Size size = HwndMeasureText(hwnd, "Foo");
    int staticDy = size.dy + DpiScale(hwnd, 6);

    y = r.dy - gBottomPartDy;
    int dx = r.dx - (margin * 2) - DpiScale(hwnd, 2);

    x += DpiScale(hwnd, 2);

    // build options controls going from the bottom
    y -= (staticDy + margin);

    RECT rc;
    int checkDy;
    {
        const char* s = _TRA("Install for all users");
        bool isChecked = cli->allUsers;
        // Show the options when the scope came from the command line, not for the default.
        if (isChecked && gCli->allUsers) {
            showOptions = true;
        }
        wnd->checkboxForAllUsers = CreateCheckbox(hwnd, s, isChecked);
        wnd->checkboxForAllUsers->onStateChanged = MkFunc0Void(ForAllUsersStateChanged);

        checkDy = wnd->checkboxForAllUsers->GetIdealSize().dy;
        rc = {x, y, x + dx, y + checkDy};
        wnd->checkboxForAllUsers->SetPos(&rc);
        y -= checkDy;
    }

    // a bit more space between text box and checkboxes
    y -= (DpiScale(hwnd, 4) + margin);

    wnd->btnBrowseDir = CreateDefaultButton(hwnd, "&...", isRtl);
    wnd->btnBrowseDir->onClick = MkFunc0(OnButtonBrowse, wnd);

    Size btnSize2 = wnd->btnBrowseDir->GetIdealSize();

    Edit::CreateArgs eargs;
    eargs.parent = hwnd;
    eargs.withBorder = true;
    eargs.isRtl = IsUIRtl();

    wnd->editInstallationDir = new Edit();
    HWND ehwnd = wnd->editInstallationDir->Create(eargs);
    wnd->editInstallationDir->SetText(cli->installDir);

    int editDy = wnd->editInstallationDir->GetIdealSize().dy;

    int btnDx = editDy; // btnDx == btnDy
    x = r.dx - margin - btnDx;
    wnd->btnBrowseDir->SetBounds({x, y, btnDx, btnDx});

    x = margin;
    dx = r.dx - (2 * margin) - btnDx - DpiScale(hwnd, 4);

    rc = {x, y, x + dx, y + editDy};
    wnd->editInstallationDir->SetBounds(rc);

    y -= editDy;

    const char* s2 = _TRA("Install SiporaPDF in &folder:");
    rc = {x, y, x + r.dx, y + staticDy};

    Static::CreateArgs args;
    args.parent = hwnd;
    args.text = s2;
    args.isRtl = IsUIRtl();

    wnd->staticInstDir = new Static();
    wnd->staticInstDir->Create(args);
    wnd->staticInstDir->SetBounds(rc);

    wnd->showOptions = showOptions;
    UpdateUIForOptionsState(wnd);

    HWND hwnds[8] = {};
    int nHwnds = 0;
    hwnds[nHwnds++] = wnd->btnInstall->hwnd;
    hwnds[nHwnds++] = wnd->editInstallationDir->hwnd;
    hwnds[nHwnds++] = wnd->btnBrowseDir->hwnd;
    hwnds[nHwnds++] = wnd->checkboxForAllUsers->hwnd;
    hwnds[nHwnds++] = wnd->btnOptions->hwnd;
    SetTabOrder(hwnds, nHwnds);

    SetInstallButtonElevationState();
    HwndSetFocus(wnd->btnInstall->hwnd);
}
//] ACCESSKEY_GROUP Installer

static LRESULT CALLBACK WndProcInstallerFrame(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    bool handled;

    LRESULT res = 0;
    res = TryReflectMessages(hwnd, msg, wp, lp);
    if (res) {
        return res;
    }

    switch (msg) {
        case WM_CTLCOLORSTATIC: {
            if (gWnd->hbrBackground == nullptr) {
                gWnd->hbrBackground = CreateSolidBrush(sipora::InstallerBgColor());
            }
            HDC hdc = (HDC)wp;
            SetTextColor(hdc, sipora::InstallerTextColor());
            SetBkMode(hdc, TRANSPARENT);
            return (LRESULT)gWnd->hbrBackground;
        }

        case WM_CLOSE:
            if (gWnd && gWnd->hThread) {
                return 0;
            }
            return DefWindowProc(hwnd, msg, wp, lp);

        case WM_DESTROY:
            PostQuitMessage(0);
            break;

        case WM_ERASEBKGND:
            return TRUE;

        case WM_PAINT: {
            OnPaintFrame(hwnd, gWnd->showOptions);
            break;
        }

        case WM_COMMAND: {
            handled = InstallerOnWmCommand(wp);
            if (!handled) {
                return DefWindowProc(hwnd, msg, wp, lp);
            }
            break;
        }

        case WM_APP_START_INSTALLATION: {
            StartInstallation(gWnd);
            SetForegroundWindow(hwnd);
            break;
        }

        case WM_APP_INSTALLATION_FINISHED: {
            OnInstallationFinished(&gCliNew);
            break;
        }

        default:
            return DefWindowProc(hwnd, msg, wp, lp);
    }

    return 0;
}

#define kInstallerWindowClassName L"SUMATRA_PDF_INSTALLER_FRAME"

static bool CreateInstallerWnd(Flags* cli) {
    gWnd = new InstallerWnd();
    {
        WNDCLASSEX wcex{};

        FillWndClassEx(wcex, kInstallerWindowClassName, WndProcInstallerFrame);
        auto h = GetModuleHandleW(nullptr);
        WCHAR* resName = MAKEINTRESOURCEW(GetAppIconID());
        wcex.hIcon = LoadIconW(h, resName);

        ATOM atom = RegisterClassExW(&wcex);
        ReportIf(!atom);
        if (atom == 0) {
            logf("CreateInstallerWindow: RegisterClassExW() failed\n");
            return false;
        }
    }

    TempStr title = str::DupTemp(_TRA("SiporaPDF Installer"));
    DWORD exStyle = 0;
    if (trans::IsCurrLangRtl()) {
        exStyle = WS_EX_LAYOUTRTL;
    }
    const WCHAR* winCls = kInstallerWindowClassName;
    int x = CW_USEDEFAULT;
    int y = CW_USEDEFAULT;
    int dx = GetInstallerWinDx();
    int dy = kInstallerWinDy;
    DWORD dwStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    HMODULE h = GetModuleHandleW(nullptr);
    TempWStr titleW = ToWStrTemp(title);
    HWND hwnd = CreateWindowExW(exStyle, winCls, titleW, dwStyle, x, y, dx, dy, nullptr, nullptr, h, nullptr);
    if (!hwnd) {
        return false;
    }
    gWnd->hwnd = hwnd;
    DpiScale(hwnd, dx, dy);
    HwndResizeClientSize(hwnd, dx, dy);
    CreateInstallerWindowControls(gWnd, cli);
    return true;
}

static bool CreateInstallerWindow(Flags* cli) {
    gDefaultMsg = _TRA("Thank you for choosing SiporaPDF!");
    if (!CreateInstallerWnd(cli)) {
        return false;
    }
    auto autoStartInstall = cli->runInstallNow || cli->fastInstall;
    // TODO: gHwndFrame is shared between installer and uninstaller windows
    gHwndFrame = gWnd->hwnd;
    if (autoStartInstall) {
        PostMessageW(gWnd->hwnd, WM_APP_START_INSTALLATION, 0, 0);
    }

    SetDefaultMsg();

    CenterDialog(gWnd->hwnd);
    ShowWindow(gWnd->hwnd, SW_SHOW);

    return true;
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
            if (!IsDialogMessage(gWnd->hwnd, &msg)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
        }
    }
}

static void ShowNoEmbeddedFiles(const char* msg) {
    if (gCli->silent) {
        log(msg);
        return;
    }
    MsgBox(nullptr, msg, "Error", MB_OK);
}

static LoadedDataResource gLoadedArchive;

static bool OpenEmbeddedFilesArchive() {
    if (gArchive.filesCount > 0) {
        log("OpenEmbeddedFilesArchive: already opened\n");
        return true;
    }
    bool ok = LockDataResource(IDR_DLL_PAK, &gLoadedArchive);
    if (!ok) {
        ShowNoEmbeddedFiles("No embedded files");
        return false;
    }

    auto data = gLoadedArchive.data;
    auto size = gLoadedArchive.dataSize;
    ok = lzma::ParseSimpleArchive(data, (size_t)size, &gArchive);
    if (!ok) {
        ShowNoEmbeddedFiles("Embedded lzsa archive is corrupted");
        return false;
    }
    if (gArchive.filesCount != 1 || !str::EqI(gArchive.files[0].name, SIPORA_INSTALL_PAYLOAD)) {
        gArchive.filesCount = 0;
        ShowNoEmbeddedFiles("The SiporaPDF installer payload is invalid.");
        return false;
    }
    log("OpenEmbeddedFilesArchive: opened archive\n");
    return true;
}

u32 GetLibmupdfDllSize() {
    bool ok = OpenEmbeddedFilesArchive();
    if (!ok) {
        return 0;
    }
    auto archive = &gArchive;
    int nFiles = archive->filesCount;
    lzma::FileInfo* fi;
    for (int i = 0; i < nFiles; i++) {
        fi = &archive->files[i];
        if (!str::EqI(fi->name, "libmupdf.dll")) {
            continue;
        }
        return (u32)fi->uncompressedSize;
    }
    return 0;
}

bool ExtractInstallerFiles(char* dir) {
    logf("ExtractInstallerFiles() to '%s'\n", dir);
    bool ok = OpenEmbeddedFilesArchive() && dir::CreateAll(dir);
    if (!ok) {
        log("  dir::CreateAll() failed\n");
        LogLastError();
        NotifyFailed(_TRA("Couldn't create the installation directory"));
        return false;
    }

    ok = CopySelfToDir(dir);
    if (!ok) {
        NotifyFailed(_TRA("Could not copy the SiporaPDF executable. Close SiporaPDF and try again."));
        return false;
    }
    ProgressStep();
    // on error, ExtractFiles() shows error message itself
    return ExtractInstallerFiles(&gArchive, dir);
}

int RunInstaller() {
    constexpr const char* logHeader = "------------- Starting SiporaPDF installation\n";
    trans::SetCurrentLangByCode(trans::DetectUserLang());

    const char* installerLogPath = nullptr;

    gCliNew.log = gCli->log;
    gCliNew.allUsers = gCli->allUsers;
    gCliNew.silent = gCli->silent;
    gCliNew.runInstallNow = gCli->runInstallNow;
    gCliNew.fastInstall = gCli->fastInstall;
    if (gCli->log) {
        installerLogPath = GetInstallerLogPath();
        if (installerLogPath) {
            StartLogToFile(installerLogPath, true);
        }
    }
    log(logHeader);
    {
        DWORD parentPid = 0;
        TempStr path = GetParentProcessPath(&parentPid);
        if (path) {
            logf("Parent process: pid=%d, path='%s'\n", (int)parentPid, path);
        } else if (parentPid != 0) {
            logf("Parent process: pid=%d, path unknown\n", (int)parentPid);
        } else {
            logf("Parent process: unknown\n");
        }
    }
    if (!OpenEmbeddedFilesArchive()) return 1;

    // An interactive installation without a scope or folder on the command line starts as an install for all users.
    bool interactive = !gCli->silent && !gCli->fastInstall && !gCli->runInstallNow;
    if (interactive && !gCli->allUsers && !gCli->installDir) {
        gCliNew.allUsers = SiporaDefaultInstallForAllUsers(GetRegisteredInstallDirTemp(false) != nullptr,
                                                           GetRegisteredInstallDirTemp(true) != nullptr);
    }

    gCliNew.installDir = str::Dup(gCli->installDir);
    if (!gCliNew.installDir) {
        auto dir = GetDefaultInstallationDirTemp(gCliNew.allUsers);
        gCliNew.installDir = str::Dup(dir);
    }
    char* cmdLine = ToUtf8Temp(GetCommandLineW());
    logf("RunInstaller: '%s', cmdLine: '%s', installing into dir '%s'\n", GetSelfExePathTemp(), cmdLine,
         gCliNew.installDir);

    int ret = 0;

    // restart as admin if necessary. in non-silent mode it happens after clicking
    // Install button
    bool requiresSilentElevation = gCli->silent || gCli->fastInstall || gCli->runInstallNow;
    bool isElevated = IsProcessRunningElevated();
    logf("RunInstaller: requiresSilentElevation: %d, isElevated: %d\n", (int)requiresSilentElevation, (int)isElevated);
    if (requiresSilentElevation && !isElevated) {
        bool needsElevation = gCliNew.allUsers;
        logf("RunInstaller: needsElevation: %d\n", (int)needsElevation);
        if (needsElevation) {
            return RestartElevatedForAllUsers(&gCliNew) ? 0 : 1;
        }
    }

    if (gCli->silent) {
        gInstallStarted = true;
        InstallerThread(&gCliNew);
        ret = gInstallFailed ? 1 : 0;
    } else {
        log("Before CreateInstallerWindow()\n");
        if (!CreateInstallerWindow(&gCliNew)) {
            log("CreateInstallerWindow() failed\n");
            ret = 1;
            goto Exit;
        }
        log("Before SetForegroundWindow()\n");
        SetForegroundWindow(gWnd->hwnd);
        log("Before RunApp()\n");
        ret = RunApp();
        if (gInstallFailed) {
            ret = 1;
        }
        logfa("RunApp() returned %d\n", ret);
    }

    log("Installer finished\n");
Exit:
    StopLogToFile();
    if (!gCli->silent) {
        if (installerLogPath && gInstallStarted) {
            RunNonElevated(installerLogPath);
        } else if (ret != 0) {
            // If installation failed without a streamed log, save the setup portion of the buffer.
            installerLogPath = GetInstallerLogPath();
            if (installerLogPath && WriteCurrentLogToFile(installerLogPath, logHeader)) {
                LaunchFileIfExists(installerLogPath);
            }
        }
    }
#if 0 // technically a leak but there's no point
    str::Free(installerLogPath);
    str::Free(gFirstError);
#endif
    return ret;
}
