/* SiporaPDF: restarting outside another app's package. License: GPLv3. */
#pragma once

struct Flags;

// True when path is dir or inside it. Compares without regard to ASCII case; dir may end with a backslash.
bool IsPathInDir(const char* path, const char* dir);

// Returns nullptr when a viewer started with flags inside another app's package should restart outside it, otherwise
// a short reason to carry on in place. appDataDir is the absolute -appdata directory, or nullptr. redirectedDirs are
// the folders whose writes a package redirects (the user's AppData folders).
const char* PackageRestartBlocker(const Flags& flags, const char* appDataDir, const char* const* redirectedDirs,
                                  int nRedirectedDirs);

// The part of cmdLine after the program name and the white space that follows it, split as CommandLineToArgvW()
// splits it. Returns nullptr for a command line that starts with white space or has an empty program name.
const WCHAR* SkipProgramName(const WCHAR* cmdLine);

// Parameters for restarting with the arguments of cmdLine: the hidden switch -package-restarted <originalPid>,
// then cmdLine's arguments exactly as they are. Returns nullptr when SkipProgramName() does.
TempWStr PackageRestartParamsTemp(const WCHAR* cmdLine, DWORD originalPid);

// True when exists() is true for every file named on the command line. A name with a ?page=... style suffix also
// counts when the name without the suffix exists.
bool AllNamedFilesExist(const StrVec& fileNames, bool (*exists)(const char* path));

// At startup, before the settings are loaded: inside another app's package, restarts the viewer outside it when the
// command line allows; in a viewer started that way, answers the original process. Returns true when this process
// should exit now.
bool RestartOutsidePackageIfNeeded(const Flags& flags);
