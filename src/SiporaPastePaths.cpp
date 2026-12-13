/* License: Simplified BSD (see COPYING.BSD) */

#include "utils/BaseUtil.h"
#include "utils/FileUtil.h"

#include "SiporaPastePaths.h"

static bool IsAsciiLetter(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

// "C:" followed by a slash or backslash
static bool StartsWithDrive(const char* s) {
    return IsAsciiLetter(s[0]) && s[1] == ':' && (s[2] == '\\' || s[2] == '/');
}

// Length in bytes of the space at s, or 0. Besides ASCII whitespace, this counts the no-break space (U+00A0) and the
// invisible marks that can come with a copied path: U+200E, U+200F, U+202A to U+202E and U+FEFF.
static int SpaceLenAt(const char* s) {
    const u8* u = (const u8*)s;
    if (str::IsWs(s[0])) {
        return 1;
    }
    if (u[0] == 0xC2 && u[1] == 0xA0) {
        return 2;
    }
    if (u[0] == 0xE2 && u[1] == 0x80 && (u[2] == 0x8E || u[2] == 0x8F || (u[2] >= 0xAA && u[2] <= 0xAE))) {
        return 3;
    }
    if (u[0] == 0xEF && u[1] == 0xBB && u[2] == 0xBF) {
        return 3;
    }
    return 0;
}

// Length in bytes of the space that ends at e (s <= e), or 0.
static int SpaceLenBefore(const char* s, const char* e) {
    for (int n = 1; n <= 3; n++) {
        if (e - s >= n && SpaceLenAt(e - n) == n) {
            return n;
        }
    }
    return 0;
}

// Removes spaces from both ends of s, in place, and returns the new start.
static char* TrimSpaces(char* s) {
    while (int n = SpaceLenAt(s)) {
        s += n;
    }
    char* e = s + str::Len(s);
    while (int n = SpaceLenBefore(s, e)) {
        e -= n;
    }
    *e = 0;
    return s;
}

// The path named by a file: URL (url is the text after "file:"), with forward or backward slashes, or nullptr.
static TempStr FileUrlToPathTemp(const char* url) {
    TempStr s = str::DupTemp(url);
    // a query or fragment is not part of the path
    char* end = s;
    while (*end && *end != '?' && *end != '#') {
        end++;
    }
    *end = 0;
    if (str::Find(s, "%00")) {
        return nullptr;
    }
    url::DecodeInPlace(s);

    char* p = s;
    if (p[0] == '/' && p[1] == '/') {
        // file://host/...: no host, localhost, a server, or (not standard) a drive
        char* host = p + 2;
        char* hostEnd = host;
        while (*hostEnd && *hostEnd != '/' && *hostEnd != '\\') {
            hostEnd++;
        }
        size_t hostLen = (size_t)(hostEnd - host);
        if (hostLen == 0 || (hostLen == 9 && str::EqNI(host, "localhost", 9))) {
            p = hostEnd;
        } else if (hostLen == 2 && StartsWithDrive(host)) {
            return host;
        } else {
            return str::JoinTemp("\\\\", host);
        }
    }
    // p is "/C:/dir/file", "C:/dir/file", or "//server/share/file" (from file:////server/share/file, also with a
    // fifth slash)
    if (p[0] == '/' && StartsWithDrive(p + 1)) {
        return p + 1;
    }
    if (StartsWithDrive(p)) {
        return p;
    }
    if (p[0] == '/' && p[1] == '/') {
        while (p[2] == '/') {
            p++;
        }
        return p;
    }
    return nullptr;
}

// C:\... or \\server\share..., with backslashes. Device paths (\\.\, \\?\) and colons after the drive (which
// would name an alternate data stream) are not accepted.
static bool IsAcceptedAbsolutePath(const char* s) {
    const char* rest = nullptr;
    if (IsAsciiLetter(s[0]) && s[1] == ':' && s[2] == '\\') {
        rest = s + 3;
    } else if (s[0] == '\\' && s[1] == '\\') {
        const char* server = s + 2;
        if (server[0] == 0 || server[0] == '\\' || server[0] == '?') {
            return false;
        }
        if (server[0] == '.' && (server[1] == '\\' || server[1] == 0)) {
            return false;
        }
        const char* sep = str::FindChar(server, '\\');
        if (!sep || sep[1] == 0 || sep[1] == '\\') {
            return false;
        }
        rest = server;
    } else {
        return false;
    }
    if (*rest == 0 || str::FindChar(rest, ':')) {
        return false;
    }
    for (const char* p = rest; *p; p++) {
        if ((u8)*p < 0x20) {
            return false;
        }
    }
    return true;
}

TempStr PastedLineToPathTemp(const char* line) {
    if (!line) {
        return nullptr;
    }
    char* s = TrimSpaces(str::DupTemp(line));
    size_t n = str::Len(s);
    if (n >= 2 && s[0] == '"' && s[n - 1] == '"') {
        s[n - 1] = 0;
        s = TrimSpaces(s + 1);
    }
    if (str::StartsWithI(s, "file:")) {
        s = FileUrlToPathTemp(s + 5);
        if (!s) {
            return nullptr;
        }
    }
    str::TransCharsInPlace(s, "/", "\\");
    if (!IsAcceptedAbsolutePath(s)) {
        return nullptr;
    }
    return s;
}

bool ParsePastedFilePaths(const char* text, StrVec& paths) {
    if (!text) {
        return false;
    }
    StrVec found;
    const char* s = text;
    while (*s) {
        const char* e = s;
        while (*e && *e != '\r' && *e != '\n') {
            e++;
        }
        char* line = TrimSpaces(str::DupTemp(s, (size_t)(e - s)));
        s = *e ? e + 1 : e;
        if (*line == 0) {
            continue;
        }
        if (found.Size() == kMaxPastedPaths) {
            return false;
        }
        TempStr path = PastedLineToPathTemp(line);
        if (!path || !file::Exists(path)) {
            return false;
        }
        found.Append(path);
    }
    if (found.IsEmpty()) {
        return false;
    }
    for (char* path : found) {
        paths.Append(path);
    }
    return true;
}
