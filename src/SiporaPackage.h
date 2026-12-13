/* SiporaPDF: leaving another app's package at startup. License: GPLv3. */
#pragma once

// Win32 and COM only, so that this file can be compiled on its own.

// A process started by a packaged app usually runs inside that app's package: it has the app's package identity, and
// its writes to the user's AppData folders go to the package's private store. Some apps start processes without
// package identity whose writes are still redirected. These functions detect both and start the program again
// through the desktop shell (Explorer), whose processes run outside any package.

// Returns true when this process has package identity. familyName (optional) receives the package family name,
// or an empty string if it cannot be read.
bool HasPackageIdentity(WCHAR* familyName, int familyNameCap);

// The final path of an existing file or folder, with links and redirections resolved and without a \\?\ prefix.
bool GetFinalPath(const WCHAR* path, WCHAR* buf, int cap);

// Finds out whether a new file in dir would be stored in another folder, as a package's file system virtualization
// does, by creating and deleting a hidden temporary file there. Returns true when it would; storeDir then receives
// the folder that held the file.
bool FindRedirectedWrites(const WCHAR* dir, WCHAR* storeDir, int storeDirCap);

enum class PackageRestart {
    // the desktop shell could not be asked to start the new process
    NotStarted,
    // the new process did not answer in time
    NoAnswer,
    // the new process cannot see the files named on the command line
    Declined,
    // the new process has taken over the command line
    TakenOver,
};

// Asks the desktop shell to start exe with params in dir, shown with showCmd, and waits for the new process to answer
// with PackageRestartAnswer(<this process id>, ...). After TakenOver, also waits (with a limit) until the new process
// calls PackageRestartDone() or exits. Waits dispatch this thread's messages. COM must be initialized on this thread.
PackageRestart RestartFromDesktopShell(const WCHAR* exe, const WCHAR* params, const WCHAR* dir, int showCmd);

// In the new process: answers the process originalPid that started it, taking over its command line or declining it.
// After taking over, the original process waits until PackageRestartDone() is called or this process exits.
// Returns false when the original process is no longer waiting.
bool PackageRestartAnswer(DWORD originalPid, bool takeOver);

// In the new process, once the command line has been handled: lets the original process exit. Safe to call more than
// once, and in any process.
void PackageRestartDone();
