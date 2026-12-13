/* SiporaPDF taskbar jump list: the task entries. License: GPLv3. */
#pragma once

// The Tasks section of the taskbar jump list (SiporaJumpList.cpp) holds one shortcut to the installed executable
// per task. Needs BaseUtil.h.

enum class JumpListTask {
    // a new window with the start page
    NewWindow = 0,
    // the Open dialog; the chosen files open as double-clicked files do
    OpenFile = 1,
};

constexpr int kJumpListTaskCount = 2;

// Command-line arguments of the task's shortcut. A start without arguments asks a running instance for a new
// window (the [NewWindow] DDE command) and otherwise starts as usual; -new-window is not used because, with an
// instance running, it makes the new process open its own window.
inline const char* JumpListTaskArgs(JumpListTask task) {
    switch (task) {
        case JumpListTask::OpenFile:
            return "-open-dialog";
        case JumpListTask::NewWindow:
        default:
            return "";
    }
}

// Returns a menu label without its access key, for text shown outside menus: "New &window" -> "New window",
// "Neues &Fenster" -> "Neues Fenster", a "(&W)" suffix as in "新建窗口(&W)" is dropped with the space before it,
// and "&&" becomes "&".
inline TempStr StripAccessKeyTemp(const char* s) {
    str::Str out;
    const char* p = s ? s : "";
    while (*p) {
        if (p[0] == '(' && p[1] == '&' && p[2] && p[2] != '&' && p[3] == ')') {
            while (out.Size() > 0 && out.Last() == ' ') {
                out.RemoveLast();
            }
            p += 4;
            continue;
        }
        if (p[0] == '&') {
            if (p[1] == '&') {
                out.AppendChar('&');
                p += 2;
            } else {
                p++;
            }
            continue;
        }
        out.AppendChar(*p);
        p++;
    }
    return str::DupTemp(out.CStr());
}
