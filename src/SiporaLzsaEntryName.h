#pragma once

namespace lzma {

inline bool IsSafeEntryComponent(const char* component, size_t len) {
    if (len == 0 || component[len - 1] == '.' || component[len - 1] == ' ') {
        return false;
    }
    // DOS device names also work with extensions and spaces before the dot.
    const char* dot = (const char*)memchr(component, '.', len);
    size_t stemLen = dot ? (size_t)(dot - component) : len;
    while (stemLen && component[stemLen - 1] == ' ') {
        stemLen--;
    }
    const char* devices[] = {"CON", "PRN", "AUX", "NUL", "CONIN$", "CONOUT$"};
    for (const char* device : devices) {
        if (stemLen == str::Len(device) && str::EqNI(component, device, stemLen)) {
            return false;
        }
    }
    if (stemLen >= 4 && (str::EqNI(component, "COM", 3) || str::EqNI(component, "LPT", 3))) {
        if (stemLen == 4 && component[3] >= '1' && component[3] <= '9') {
            return false;
        }
        // Windows recognizes the Latin-1 superscript digits in these names as well.
        if (stemLen == 5 && (u8)component[3] == 0xC2 &&
            ((u8)component[4] == 0xB9 || (u8)component[4] == 0xB2 || (u8)component[4] == 0xB3)) {
            return false;
        }
    }
    return true;
}

inline bool IsSafeEntryName(const char* name, size_t len) {
    const char* component = name;
    for (const char* p = name; p != name + len; p++) {
        u8 c = (u8)*p;
        if (c < 32 || strchr(":<>|\"?*", c)) {
            return false;
        }
        if (c == '/' || c == '\\') {
            if (!IsSafeEntryComponent(component, p - component)) {
                return false;
            }
            component = p + 1;
        }
    }
    return IsSafeEntryComponent(component, name + len - component);
}

} // namespace lzma
