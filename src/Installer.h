/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

constexpr int kInstallerWinDy = 340;

// This is the height of the lower part
extern int gBottomPartDy;

extern int gButtonDy;

#define WM_APP_INSTALLATION_FINISHED (WM_APP + 1)
#define WM_APP_START_INSTALLATION (WM_APP + 2)

extern char* gFirstError;
extern const char* gDefaultMsg;
extern HWND gHwndFrame;
extern char* gMsgError;

extern Gdiplus::Color COLOR_MSG_WELCOME;
extern Gdiplus::Color COLOR_MSG_OK;
extern Gdiplus::Color COLOR_MSG_INSTALLATION;
extern Gdiplus::Color COLOR_MSG_FAILED;
extern Gdiplus::Color gCol1;
extern Gdiplus::Color gCol1Shadow;
extern Gdiplus::Color gCol2;
extern Gdiplus::Color gCol2Shadow;
extern Gdiplus::Color gCol3;
extern Gdiplus::Color gCol3Shadow;
extern Gdiplus::Color gCol4;
extern Gdiplus::Color gCol4Shadow;
extern Gdiplus::Color gCol5;
extern Gdiplus::Color gCol5Shadow;

void OnPaintFrame(HWND hwnd, bool skipoMessage);
void AnimStep();

void NotifyFailed(const char* msg);

void SetMsg(const char* msg, Gdiplus::Color color);
void SetDefaultMsg();

TempStr GetShortcutPathTemp(int csidl);
bool ExtractInstallerFiles(char* dir);
HANDLE AcquireSiporaSetupLock();
TempStr NormalizeSiporaInstallDirTemp(const char* dir);
TempStr GetRegisteredInstallDirTemp(bool allUsers);
TempStr GetDefaultSiporaInstallDirTemp(bool allUsers);
bool IsOwnedInstallDirectory(const char* dir, bool allUsers);
bool IsSafeInstallFile(const char* path);
bool IsEmptyInstallDirectory(const char* dir);
bool PrepareInstallDirectory(const char* dir, bool allUsers);
TempStr CreateSiporaUninstallerTempDir();
bool IsSiporaUninstallerTempDir(const char* dir);
char* GetInstallerLogPath();

TempStr GetRegPathUninstTemp(const char* appName);

// Installer.cpp
bool RemoveAppShortcuts(bool allUsers, const char* installedExePath);

// RegistryInstaller.cpp

bool WriteUninstallerRegistryInfo(HKEY hkey, bool allUsers, const char* installedExePat);
bool WriteExtendedFileExtensionInfo(HKEY hkey, const char* installedExePat);
bool RemoveUninstallerRegistryInfo(HKEY hkey);
bool RemoveInstallRegistryKeys(HKEY hkey, const char* installedExePath);
int GetInstallerWinDx();
