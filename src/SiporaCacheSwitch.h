/* SiporaPDF extended render cache switch. License: GPLv3. */
#pragma once

// The extended render cache is on unless it is turned off for the current run
// (Options dialog) or at every start (PageCacheEnabled = false in the settings
// file). The run state is never saved.
struct ExtendedCacheSwitch {
    // PageCacheEnabled as last read from or written to the settings file
    bool savedEnabled = true;
    // the cache is off until the program exits
    bool offThisRun = false;
};

inline ExtendedCacheSwitch ExtendedCacheAtStart(bool savedEnabled) {
    ExtendedCacheSwitch s;
    s.savedEnabled = savedEnabled;
    s.offThisRun = !savedEnabled;
    return s;
}

// Options dialog closed with OK. offTicked is the state of "Turn extended render
// cache off until next restart". A checkbox that differs from the current run
// state clears the permanent setting and sets the run state; otherwise nothing
// changes. Returns true if the run state changed.
inline bool ExtendedCacheFromOptions(ExtendedCacheSwitch& s, bool offTicked) {
    if (offTicked == s.offThisRun) {
        return false;
    }
    s.savedEnabled = true;
    s.offThisRun = offTicked;
    return true;
}

// The settings file was reloaded. A changed PageCacheEnabled value applies to
// the run; an unchanged one keeps the run state. Returns true if the run state
// changed.
inline bool ExtendedCacheOnReload(ExtendedCacheSwitch& s, bool savedEnabled) {
    if (savedEnabled == s.savedEnabled) {
        return false;
    }
    bool wasOff = s.offThisRun;
    s.savedEnabled = savedEnabled;
    s.offThisRun = !savedEnabled;
    return wasOff != s.offThisRun;
}

extern ExtendedCacheSwitch gExtendedCache;

inline bool ExtendedCacheEnabled() {
    return !gExtendedCache.offThisRun;
}

// applies a run state change to the documents open in all windows
void ApplyExtendedCacheToWindows();
