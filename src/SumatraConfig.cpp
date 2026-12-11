/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "utils/BaseUtil.h"
#include "utils/BuildConfig.h"
#include "../mupdf/include/mupdf/fitz/version.h"

#if __has_include("SiporaBuildConfig.h")
#include "SiporaBuildConfig.h"
#endif

#include "resource.h"
#include "Commands.h"
#include "Version.h"
#include "SumatraConfig.h"

#if defined(DEBUG)
bool gIsDebugBuild = true;
#else
bool gIsDebugBuild = false;
#endif

#if defined(ASAN_BUILD)
bool gIsAsanBuild = true;
#else
bool gIsAsanBuild = false;
#endif

#if defined(PRE_RELEASE_VER)
bool gIsPreReleaseBuild = true;
#else
bool gIsPreReleaseBuild = false;
#endif

#if defined(BUILT_ON)
const char* builtOn = QM(BUILT_ON);
#else
const char* builtOn = nullptr;
#endif

const char* currentVersion = SIPORA_RELEASE_VERSION;

#if defined(PRE_RELEASE_VER)
const char* preReleaseVersion = QM(PRE_RELEASE_VER);
#else
const char* preReleaseVersion = nullptr;
#endif

#if defined(SIPORA_GIT_COMMIT)
const char* gitCommidId = SIPORA_GIT_COMMIT;
#elif defined(GIT_COMMIT_ID)
const char* gitCommidId = QM(GIT_COMMIT_ID);
#else
const char* gitCommidId = nullptr;
#endif

#ifdef DISABLE_DOCUMENT_RESTRICTIONS
bool gDisableDocumentRestrictions = true;
#else
bool gDisableDocumentRestrictions = false;
#endif

bool gIsStoreBuild = false;

int GetAppIconID() {
    return IDI_SUMATRAPDF;
}

const char* GetCommitID() {
    if (gitCommidId) {
        return gitCommidId;
    }
    return "unknown";
}

const char* GetMuPdfVersion() {
    return FZ_VERSION;
}

TempStr GetBuildInfoTemp() {
#if defined(_M_ARM64)
    const char* architecture = "arm64";
#elif defined(_WIN64)
    const char* architecture = "x64";
#else
    const char* architecture = "x86";
#endif
    return str::FormatTemp(SIPORA_BUILD_INFO_FORMAT, architecture, GetCommitID(), GetMuPdfVersion());
}
