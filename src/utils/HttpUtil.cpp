/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "utils/BaseUtil.h"
#include "utils/ThreadUtil.h"
#include "utils/FileUtil.h"
#include "utils/ScopedWin.h"
#include "utils/WinUtil.h"
#include "utils/HttpUtil.h"

#include "utils/Log.h"

// The portable fork has no in-process HTTP client. Explicit browser actions
// still use the existing shell path and remain subject to document restrictions.
bool IsHttpRspOk(const HttpRsp*) {
    return false;
}

bool HttpGet(const char*, HttpRsp* rsp) {
    if (rsp) {
        rsp->error = ERROR_ACCESS_DISABLED_BY_POLICY;
    }
    return false;
}

bool HttpGetToFile(const char*, const char*, const Func1<HttpProgress*>&) {
    return false;
}

bool HttpPost(const char*, int, const char*, str::Str*, str::Str*) {
    return false;
}
