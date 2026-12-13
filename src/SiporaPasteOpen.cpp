/* SiporaPDF: open files from the clipboard. License: GPLv3. */

#include "utils/BaseUtil.h"
#include "utils/WinUtil.h"

#include "wingui/UIModels.h"

#include "Settings.h"
#include "DocController.h"
#include "MainWindow.h"
#include "Canvas.h"
#include "Notifications.h"
#include "Translations.h"
#include "SiporaPastePaths.h"
#include "SiporaPasteOpen.h"

// longer clipboard text is not read as file paths
constexpr size_t kMaxPastedTextLen = (size_t)kMaxPastedPaths * 32 * 1024;

static bool OpenClipboardRetry(HWND hwnd) {
    // another program can hold the clipboard open for a moment
    for (int i = 0; i < 5; i++) {
        if (OpenClipboard(hwnd)) {
            return true;
        }
        Sleep(20);
    }
    return false;
}

// The clipboard's text as UTF-8, or nullptr when it has none or the text is too long to be a list of paths.
// Caller frees.
static char* ReadClipboardText() {
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (!h) {
        return nullptr;
    }
    const WCHAR* ws = (const WCHAR*)GlobalLock(h);
    if (!ws) {
        return nullptr;
    }
    char* res = nullptr;
    size_t len = wcsnlen(ws, GlobalSize(h) / sizeof(WCHAR));
    if (len <= kMaxPastedTextLen) {
        res = ToUtf8(ws, len);
    }
    GlobalUnlock(h);
    return res;
}

void PasteOpenFromClipboard(MainWindow* win) {
    if (!win) {
        return;
    }
    StrVec files;
    char* text = nullptr;
    if (OpenClipboardRetry(win->hwndFrame)) {
        HANDLE drop = GetClipboardData(CF_HDROP);
        if (drop) {
            // the clipboard owns the handle, so no DragFinish()
            GetDropFilesResolved((HDROP)drop, false, files);
        }
        if (files.IsEmpty()) {
            text = ReadClipboardText();
        }
        CloseClipboard();
    }

    if (files.IsEmpty() && text) {
        StrVec paths;
        if (ParsePastedFilePaths(text, paths)) {
            for (char* path : paths) {
                // resolve shortcuts as a drop does
                if (str::EndsWithI(path, ".lnk")) {
                    char* resolved = ResolveLnkTemp(path);
                    if (resolved) {
                        path = resolved;
                    }
                }
                files.Append(path);
            }
        }
    }
    str::Free(text);

    if (files.IsEmpty()) {
        ShowTemporaryNotification(win->hwndCanvas, _TRA("The clipboard has no file or file path to open."));
        return;
    }
    OpenDroppedFiles(win, files);
}
