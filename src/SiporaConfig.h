#pragma once

// Shared by C++ and the Windows resource compiler.
// See sipora/branding/LICENSE.md for the GPLv3 section 7(e) term on the SiporaPDF name and icon.
#define kAppName "SiporaPDF"
#define SIPORA_EXE_NAME kAppName ".exe"
#include "SiporaVersion.h"
#define SIPORA_PUBLISHER "SiporaPDF project"
#define SIPORA_LEGAL_COPYRIGHT L"Copyright \x00A9 2006-2026 the SumatraPDF authors; SiporaPDF changes \x00A9 2026 Chris Bartlett"
#define SIPORA_UPSTREAM "SumatraPDF 3.6.1 + 3.6 maintenance fixes (ee062cec54)"
#define SIPORA_BUILD_INFO_FORMAT kAppName " " SIPORA_RELEASE_VERSION " (Windows %s)\r\nBuild %s\r\nUpstream " SIPORA_UPSTREAM "\r\nMuPDF %s\r\n"

#define SIPORA_REPOSITORY_URL "https://github.com/BartlettCJ/SiporaPDF"
#define SIPORA_ISSUES_URL SIPORA_REPOSITORY_URL "/issues"
#define SIPORA_RELEASES_URL SIPORA_REPOSITORY_URL "/releases"
#define SIPORA_UPSTREAM_URL "https://www.sumatrapdfreader.org/"
#define SIPORA_UPSTREAM_AUTHORS_URL "https://github.com/sumatrapdfreader/sumatrapdf/blob/3.6.1rel/AUTHORS"

#define SIPORA_SETTINGS_FILE kAppName "-settings.txt"
#define SIPORA_RESTRICTIONS_FILE kAppName "-restrict.ini"
#define SIPORA_SUPPORT_DIR kAppName "-data"
#define SIPORA_LOG_FILE kAppName "-log.txt"
#define SIPORA_SETUP_LOG_FILE kAppName "-setup.log"
#define SIPORA_SETUP_TEMP_PREFIX kAppName "-setup-"
#define SIPORA_UNINSTALLER_FILE kAppName "-uninstaller.exe"
#define SIPORA_SETUP_MUTEX "Global\\" kAppName "-Setup"
#define SIPORA_INSTALL_MARKER ".SiporaPDF-install"
#define SIPORA_INSTALL_PAYLOAD "libmupdf.dll"
#define SIPORA_NOTICES_FILE "Open-source-notices.txt"

#define SIPORA_DDE_SERVER "SIPORAPDF"
#define SIPORA_DDE_TOPIC "SiporaControl"
#define SIPORA_COPYDATA_TAG 0x53504446
#define SIPORA_INSTANCE_MAP_FORMAT "Local\\" kAppName "-%08x"
#define SIPORA_LOG_PIPE "\\\\.\\pipe\\LOCAL\\SiporaPDF-Logger"
