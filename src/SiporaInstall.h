#pragma once

#include "SiporaConfig.h"

// Drive-qualified local paths only. ADS, device and UNC paths are excluded.
inline bool IsSiporaInstallPath(const char* path) {
    if (!path || !((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z'))) {
        return false;
    }
    if (path[1] != ':' || path[2] != '\\' || !path[3]) {
        return false;
    }
    for (const char* p = path + 3; *p; ++p) {
        if (*p == ':' || *p == '/' || *p == '*' || *p == '?' || *p == '"' ||
            *p == '<' || *p == '>' || *p == '|') {
            return false;
        }
        if ((!p[1] || p[1] == '\\') && (*p == '.' || *p == ' ')) {
            return false;
        }
    }
    return true;
}

inline const char* SiporaInstallMarkerPrefix(bool allUsers) {
    return allUsers ? kAppName " installation v1 machine\n" : kAppName " installation v1 user\n";
}

inline TempStr SiporaProgIdTemp(const char* extension) {
    return str::JoinTemp(kAppName, extension);
}

// Scope an interactive installation starts with. Installing for all users is the default because Windows 11's
// Settings > Default apps does not list applications installed for one user only. An existing installation for
// this user only keeps its scope, so that an update replaces it rather than adding a second copy.
inline bool SiporaDefaultInstallForAllUsers(bool installedForUser, bool installedForAllUsers) {
    return installedForAllUsers || !installedForUser;
}
