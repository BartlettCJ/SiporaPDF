/* SiporaPDF taskbar jump list. License: GPLv3. */
#pragma once

// Writes the jump list's Tasks section ("New window", "Open file...") and keeps Windows' Recent list in it, in the
// current interface language. Does nothing unless this executable is the installed copy, so that a portable or test
// copy, which shares the AppUserModelID, never points the taskbar at itself. The work runs on a background thread.
void UpdateJumpList();

// Removes the custom jump list of the AppUserModelID for the current user. Used by the uninstaller.
void DeleteJumpList();
