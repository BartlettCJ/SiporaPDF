/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "utils/BaseUtil.h"
#include "utils/FileUtil.h"
#include "utils/WinUtil.h"
#include "utils/DirIter.h"

#include "SumatraConfig.h"
#include "Version.h"
#include "Installer.h"

#include "utils/Log.h"

// All registry manipulation needed for installer / uninstaller

// list of supported file extensions for which SumatraPDF.exe will
// be registered as a candidate for the Open With dialog's suggestions
// clang-format off
static SeqStrings gSupportedExts = 
    ".pdf\0.xps\0.oxps\0.cbz\0.cbr\0.cb7\0.cbt\0" \
    ".djvu\0.chm\0.mobi\0.epub\0.azw\0.azw3\0.azw4\0" \
    ".fb2\0.fb2z\0.prc\0.tif\0.tiff\0.jp2\0.png\0" \
    ".jpg\0.jpeg\0.tga\0.gif\0.avif\0.heic\0.heif\0" \
    ".jfif\0.webp\0";
// clang-format on

// notifies Shell that file associations changed.
// Invalidates the icon and thumbnail cache.
// https://docs.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-shchangenotify
static void ShellNotifyAssociationsChanged() {
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

// caller needs to str::Free() the result
static char* GetInstallDate() {
    SYSTEMTIME st;
    GetSystemTime(&st);
    return str::Format("%04d%02d%02d", st.wYear, st.wMonth, st.wDay);
}

// Note: doesn't handle (total) sizes above 4GB
static DWORD GetDirSize(const char* dir, bool recur) {
    logf("GetDirSize(%s)\n", dir);
    i64 totalSize = 0;
    DirIter di{dir};
    di.recurse = recur;
    for (DirIterEntry* de : di) {
        i64 fileSize = GetFileSize(de->fd);
        totalSize += fileSize;
    }
    return (DWORD)totalSize;
}

bool WriteUninstallerRegistryInfo(HKEY hkey, bool allUsers, const char* installDir) {
    logf("WriteUninstallerRegistryInfo(hKey: %s, allUsers: %d, installDir: '%s')\n", RegKeyNameTemp(hkey),
         (int)allUsers, installDir);
    bool ok = true;

    TempStr installedExePath = path::JoinTemp(installDir, kExeName);
    AutoFreeStr installDate = GetInstallDate();
    // uninstaller is the same executable with a different flag
    char* uninstallerPath = installedExePath;
    TempStr uninstallCmdLine = str::FormatTemp("\"%s\" -uninstall", uninstallerPath);
    if (allUsers) {
        uninstallCmdLine = str::JoinTemp(uninstallCmdLine, " -all-users");
    }

    char* regPathUninst = GetRegPathUninstTemp(kAppName);
    // path to installed executable (or "$path,0" to force the first icon)
    ok &= LoggedWriteRegStr(hkey, regPathUninst, "DisplayIcon", installedExePath);
    ok &= LoggedWriteRegStr(hkey, regPathUninst, "DisplayName", kAppName);
    // version format: "1.2"
    ok &= LoggedWriteRegStr(hkey, regPathUninst, "DisplayVersion", SIPORA_VERSION);
    // Windows XP doesn't allow to view the version number at a glance,
    // so include it in the DisplayName
    if (!IsWindowsVistaOrGreater()) {
        char* key = str::JoinTemp(kAppName, " ", SIPORA_VERSION);
        ok &= LoggedWriteRegStr(hkey, regPathUninst, "DisplayName", key);
    }
    // non-recursive because we don't want to count space used for thumbnails
    // which is in installDir for local install
    DWORD size = GetDirSize(installDir, false) / 1024;
    // size of installed directory after copying files
    ok &= LoggedWriteRegDWORD(hkey, regPathUninst, "EstimatedSize", size);
    // current date as YYYYMMDD
    ok &= LoggedWriteRegStr(hkey, regPathUninst, "InstallDate", installDate);
    ok &= LoggedWriteRegStr(hkey, regPathUninst, "InstallLocation", installDir);
    ok &= LoggedWriteRegDWORD(hkey, regPathUninst, "NoModify", 1);
    ok &= LoggedWriteRegDWORD(hkey, regPathUninst, "NoRepair", 1);
    ok &= LoggedWriteRegStr(hkey, regPathUninst, "Publisher", kPublisherStr);
    // command line for uninstaller
    ok &= LoggedWriteRegStr(hkey, regPathUninst, "UninstallString", uninstallCmdLine);
    TempStr uninstallCmdLineSilent = str::JoinTemp(uninstallCmdLine, " -silent");
    ok &= LoggedWriteRegStr(hkey, regPathUninst, "QuietUninstallString", uninstallCmdLineSilent);
    ok &= LoggedWriteRegStr(hkey, regPathUninst, "URLInfoAbout", SIPORA_REPOSITORY_URL);
    ok &= LoggedWriteRegStr(hkey, regPathUninst, "URLUpdateInfo",
                            SIPORA_RELEASES_URL);
    if (!ok) {
        log("WriteUninstallerRegistryInfo() failed\n");
    }
    return ok;
}

static constexpr const char* kCapabilitiesKey = "SOFTWARE\\" kAppName "\\Capabilities";

static TempStr GetProgIdTemp(const char* extension) {
    return str::JoinTemp(kAppName, extension);
}

static TempStr GetOpenCommandTemp(const char* exePath) {
    return str::FormatTemp(R"("%s" "%%1" "%%2" "%%3" "%%4")", exePath);
}

static bool RegisterForDefaultPrograms(HKEY hkey) {
    bool ok = true;

    // L"SOFTWARE\\SumatraPDF\\Capabilities"
    const char* appCapabilityPath = kCapabilitiesKey;

    const char* desc = kAppName " is a document reader.";
    ok &= LoggedWriteRegStr(hkey, appCapabilityPath, "ApplicationDescription", desc);
    const char* appLongName = kAppName;
    ok &= LoggedWriteRegStr(hkey, appCapabilityPath, "ApplicationName", appLongName);

    // L"SOFTWARE\\SumatraPDF\\Capabilities\\FileAssociations"
    char* keyAssoc = str::JoinTemp(appCapabilityPath, "\\FileAssociations");

    auto ext = gSupportedExts;
    while (ext) {
        ok &= LoggedWriteRegStr(hkey, keyAssoc, ext, GetProgIdTemp(ext));
        seqstrings::Next(ext);
    }

    ok &= LoggedWriteRegStr(hkey, "SOFTWARE\\RegisteredApplications", kAppName, appCapabilityPath);
    return ok;
}

static bool RegisterForOpenWith(HKEY hkey, const char* installedExePath) {
    char* exePathQuoted = str::JoinTemp(R"(")", installedExePath, R"(")");
    TempStr cmdOpen = GetOpenCommandTemp(installedExePath);
    char* cmdPrint = str::JoinTemp(exePathQuoted, " -print-to-default \"%1\"");
    char* cmdPrintTo = str::JoinTemp(exePathQuoted, " -print-to \"%2\" \"%1\"");
    char* key;
    auto exts = gSupportedExts;
    bool ok = true;
    while (exts) {
        const char* ext = exts;
        char* progIDName = GetProgIdTemp(ext);
        char* progIDKey = str::JoinTemp("Software\\Classes\\", progIDName);
        // ok &= CreateRegKey(hkey, progIDKey);

        // .pdf => "PDF file"
        char* extUC = str::ToUpperInPlace(str::DupTemp(ext + 1));
        char* desc = str::JoinTemp(extUC, " File");
        ok &= LoggedWriteRegStr(hkey, progIDKey, nullptr, desc);
        // ok &= LoggedWriteRegStr(hkey, progIDKey, L"AppUserModelID", L"SumatraPDF"); // ???

        // Per https://docs.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-extracticona
        // ",${n}" => n is 0-based index of the icon
        // ",-${n}" => n is icon with resource id
        char* iconPath;
        if (str::Eq(ext, ".epub")) {
            iconPath = str::JoinTemp(exePathQuoted, ",2");
        } else if (str::Eq(ext, ".cbr") || str::Eq(ext, ".cbz") || str::Eq(ext, ".cbt") || str::Eq(ext, ".cb7")) {
            iconPath = str::JoinTemp(exePathQuoted, ",3");
        } else {
            iconPath = str::JoinTemp(exePathQuoted, ",1");
        }

        key = str::JoinTemp(progIDKey, "\\Application");
        ok &= LoggedWriteRegStr(hkey, key, "ApplicationCompany", SIPORA_PUBLISHER);
        ok &= LoggedWriteRegStr(hkey, key, "ApplicationName", kAppName);

        key = str::JoinTemp(progIDKey, "\\DefaultIcon");
        ok &= LoggedWriteRegStr(hkey, key, nullptr, iconPath);

        key = str::JoinTemp(progIDKey, "\\shell\\open");
        ok &= LoggedWriteRegStr(hkey, key, "Icon", iconPath);

        key = str::JoinTemp(progIDKey, "\\shell\\open\\command");
        ok &= LoggedWriteRegStr(hkey, key, nullptr, cmdOpen);

        // for PDF also register for Print/PrintTo shell actions
        if (str::Eq(ext, ".pdf")) {
            key = str::JoinTemp(progIDKey, "\\shell\\Print\\command");
            ok &= LoggedWriteRegStr(hkey, key, nullptr, cmdPrint);

            key = str::JoinTemp(progIDKey, "\\shell\\PrintTo\\command");
            ok &= LoggedWriteRegStr(hkey, key, nullptr, cmdPrintTo);
        }

        key = str::JoinTemp("Software\\Classes\\", ext, "\\OpenWithProgids");
        ok &= LoggedWriteRegNone(hkey, key, progIDName);

        seqstrings::Next(exts);
    }
    return ok;
}

#if 0
bool WriteExtendedFileExtensionInfo(HKEY hkey, const char* installedExePath) {
    bool ok = RegisterForOpenWith(hkey, installedExePath);
    if (ok) {
        ok = RegisterForDefaultPrograms(hkey);
    }
    ShellNotifyAssociationsChanged();
    return ok;
}

bool RemoveUninstallerRegistryInfo(HKEY hkey) {
    return LoggedDeleteRegKey(hkey, GetRegPathUninstTemp(kAppName));
}

bool RemoveInstallRegistryKeys(HKEY hkey, const char* installedExePath) {
    bool ok = true;
    TempStr openCommand = GetOpenCommandTemp(installedExePath);
    auto exts = gSupportedExts;
    while (exts) {
        TempStr progId = GetProgIdTemp(exts);
        TempStr progKey = str::JoinTemp("Software\\Classes\\", progId);
        TempStr commandKey = str::JoinTemp(progKey, "\\shell\\open\\command");
        TempStr command = LoggedReadRegStrTemp(hkey, commandKey, nullptr);
        if (str::EqI(command, openCommand)) {
            TempStr openWith = str::JoinTemp("Software\\Classes\\", exts, "\\OpenWithProgids");
            LoggedDeleteRegValue(hkey, openWith, progId);
            ok &= LoggedDeleteRegKey(hkey, progKey);
        }
        seqstrings::Next(exts);
    }

    TempStr app = LoggedReadRegStrTemp(hkey, "SOFTWARE\\RegisteredApplications", kAppName);
    if (str::EqI(app, kCapabilitiesKey)) {
        ok &= LoggedDeleteRegValue(hkey, "SOFTWARE\\RegisteredApplications", kAppName);
    }
    ok &= LoggedDeleteRegKey(hkey, kCapabilitiesKey);
    ShellNotifyAssociationsChanged();
    return ok;
}
