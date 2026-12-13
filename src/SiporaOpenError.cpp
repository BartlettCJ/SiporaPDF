/* License: Simplified BSD (see COPYING.BSD) */

#include "utils/BaseUtil.h"

#include "SiporaOpenError.h"

static SRWLOCK gOpenFailureLock = SRWLOCK_INIT;
static char* gOpenFailurePath = nullptr;
static char* gOpenFailureReason = nullptr;

void SetOpenFailureReason(const char* path, const char* reason) {
    char* p = str::Dup(path);
    char* r = str::Dup(reason);
    AcquireSRWLockExclusive(&gOpenFailureLock);
    char* oldPath = gOpenFailurePath;
    char* oldReason = gOpenFailureReason;
    gOpenFailurePath = p;
    gOpenFailureReason = r;
    ReleaseSRWLockExclusive(&gOpenFailureLock);
    str::Free(oldPath);
    str::Free(oldReason);
}

char* TakeOpenFailureReason(const char* path) {
    char* res = nullptr;
    char* oldPath = nullptr;
    AcquireSRWLockExclusive(&gOpenFailureLock);
    if (path && gOpenFailurePath && str::EqI(path, gOpenFailurePath)) {
        res = gOpenFailureReason;
        oldPath = gOpenFailurePath;
        gOpenFailurePath = nullptr;
        gOpenFailureReason = nullptr;
    }
    ReleaseSRWLockExclusive(&gOpenFailureLock);
    str::Free(oldPath);
    return res;
}
