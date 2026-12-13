/* License: Simplified BSD (see COPYING.BSD) */

// Keeps the reason why the last file failed to open, for the error notification.

void SetOpenFailureReason(const char* path, const char* reason);
// Returns the reason recorded for path, or nullptr, and forgets it. Caller frees.
char* TakeOpenFailureReason(const char* path);
