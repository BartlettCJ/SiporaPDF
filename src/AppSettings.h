/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

/* enum from windowState */
enum {
    WIN_STATE_NORMAL = 1, /* use remembered position and size */
    WIN_STATE_MAXIMIZED,  /* ignore position and size, maximize the window */
    WIN_STATE_FULLSCREEN,
    WIN_STATE_MINIMIZED,
};

extern bool gDontSaveSettings;
// true while the settings file is reloaded after another process or an editor changed it
extern bool gReloadingSettings;

extern Vec<SessionData*>* gInitialSessionData;

TempStr GetSettingsPathTemp();
TempStr GetSettingsFileNameTemp();

bool LoadSettings();
bool SaveSettings();
void CleanUpSettings();
void RegisterSettingsForFileChanges();
void UnregisterSettingsForFileChanges();
int GetAppFontSize(HWND hwnd = nullptr);
HFONT GetAppFont(HWND hwnd = nullptr);
int GetAppMenuFontSize(HWND hwnd = nullptr);
bool IsAppFontSizeDefault(HWND hwnd = nullptr);
HFONT GetAppMenuFont(HWND hwnd = nullptr);
HFONT GetAppBiggerFont();
HFONT GetAppTreeFont(HWND hwnd = nullptr);
HFONT GetAppSidebarLabelFont(HWND hwnd);
bool IsMenuFontSizeDefault(HWND hwnd = nullptr);
