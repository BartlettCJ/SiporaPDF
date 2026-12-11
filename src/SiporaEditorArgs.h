/* License: GPLv3 */
#pragma once

inline bool IsValidEditorPath(const char* path, bool texEscapesSpaces = false) {
    if (str::IsEmpty(path)) {
        return false;
    }
    auto isSeparator = [](char c) { return c == '\\' || c == '/'; };
    if (isSeparator(path[0]) && isSeparator(path[1]) && path[2] == '.' && isSeparator(path[3])) {
        return false; // Win32 device namespace
    }
    for (const char* p = path; *p; ++p) {
        if ((unsigned char)*p < 32 || strchr("\"<>|?", *p) || (*p == '*' && !texEscapesSpaces)) {
            return false;
        }
        if (*p == ':' && (p != path + 1 || !((path[0] >= 'A' && path[0] <= 'Z') ||
                                             (path[0] >= 'a' && path[0] <= 'z')) || !isSeparator(p[1]))) {
            return false;
        }
    }
    return !isSeparator(path[str::Len(path) - 1]);
}

// Expand editor arguments while preserving the template's existing quoting and literal text.
inline char* ExpandEditorArgs(const char* pattern, const char* path, int line, int col) {
    if (!IsValidEditorPath(path)) {
        return nullptr;
    }
    str::Str cmdline(256);
    bool quoted = false;
    bool escaped = false;
    for (const char* p = pattern; *p; ++p) {
        if (*p == '"' && !escaped) {
            quoted = !quoted;
        }
        escaped = *p == '\\' && !escaped;
        if (*p != '%' || !p[1]) {
            cmdline.AppendChar(*p);
            continue;
        }
        switch (*++p) {
            case 'f':
                if (!quoted && strchr(path, ' ')) {
                    cmdline.AppendFmt("\"%s\"", path);
                } else {
                    cmdline.Append(path);
                }
                break;
            case 'l':
                cmdline.AppendFmt("%d", line);
                break;
            case 'c':
                cmdline.AppendFmt("%d", col);
                break;
            default:
                if (*p != '%') {
                    cmdline.AppendChar('%');
                }
                cmdline.AppendChar(*p);
                break;
        }
    }
    return cmdline.StealData();
}
