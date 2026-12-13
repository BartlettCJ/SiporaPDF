/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

// code used in both Installer.cpp and Uninstaller.cpp

#include "utils/BaseUtil.h"
#include "utils/ScopedWin.h"
#include "utils/FileUtil.h"
#include "utils/WinUtil.h"
#include "utils/FrameTimeoutCalculator.h"

#include "Translations.h"

#include <sddl.h>

#include "SiporaInstall.h"

#include "Settings.h"
#include "SumatraConfig.h"
#include "GlobalPrefs.h"
#include "Flags.h"
#include "resource.h"
#include "Version.h"
#include "Installer.h"
#include "SiporaInstallerArt.h"

#include "utils/Log.h"

// set to true to enable shadow effect
constexpr bool kDrawTextShadow = true;
constexpr bool kDrawMsgTextShadow = false;

constexpr COLORREF kInstallerWinBgColor = RGB(0xff, 0xf2, 0); // yellow

constexpr DWORD kTenSecondsInMs = 10 * 1000;

using Gdiplus::Bitmap;
using Gdiplus::Color;
using Gdiplus::CompositingQualityHighQuality;
using Gdiplus::Font;
using Gdiplus::FontStyleRegular;
using Gdiplus::Graphics;
using Gdiplus::Image;
using Gdiplus::MatrixOrderAppend;
using Gdiplus::SmoothingModeAntiAlias;
using Gdiplus::SolidBrush;
using Gdiplus::StringAlignmentCenter;
using Gdiplus::StringFormat;
using Gdiplus::StringFormatFlagsDirectionRightToLeft;

Color gCol1(196, 64, 50);
Color gCol1Shadow(134, 48, 39);
Color gCol2(227, 107, 35);
Color gCol2Shadow(155, 77, 31);
Color gCol3(93, 160, 40);
Color gCol3Shadow(51, 87, 39);
Color gCol4(69, 132, 190);
Color gCol4Shadow(47, 89, 127);
Color gCol5(112, 115, 207);
Color gCol5Shadow(66, 71, 118);

Color COLOR_MSG_WELCOME(gCol5);
Color COLOR_MSG_OK(gCol5);
Color COLOR_MSG_INSTALLATION(gCol5);
Color COLOR_MSG_FAILED(gCol1);

HWND gHwndFrame = nullptr;
char* gFirstError = nullptr;
bool gForceCrash = false;
char* gMsgError = nullptr;
int gBottomPartDy = 0;
int gButtonDy = 0;

Flags* gCli = nullptr;

const char* gDefaultMsg = nullptr; // Note: translation, not freeing

static AutoFreeStr gMsg;
static Color gMsgColor;

TempStr GetRegPathUninstTemp(const char* appName) {
    return str::JoinTemp("Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\", appName);
}

void NotifyFailed(const char* msg) {
    if (!gFirstError) {
        gFirstError = str::Dup(msg);
    }
    logf("NotifyFailed: %s\n", msg);
}

void SetMsg(const char* msg, Color color) {
    gMsg.SetCopy(msg);
    gMsgColor = color;
}

HANDLE AcquireSiporaSetupLock() {
    HANDLE mutex = CreateMutexW(nullptr, TRUE, ToWStrTemp(SIPORA_SETUP_MUTEX));
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(mutex);
        return nullptr;
    }
    return mutex;
}

TempStr NormalizeSiporaInstallDirTemp(const char* dir) {
    if (str::IsEmpty(dir)) {
        return nullptr;
    }
    TempStr normalized = path::NormalizeTemp(dir);
    size_t size = str::Len(normalized);
    while (size > 3 && normalized[size - 1] == '\\') {
        normalized[--size] = 0;
    }
    return normalized;
}

TempStr GetRegisteredInstallDirTemp(bool allUsers) {
    HKEY hive = allUsers ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER;
    return LoggedReadRegStrTemp(hive, GetRegPathUninstTemp(kAppName), "InstallLocation");
}

TempStr GetDefaultSiporaInstallDirTemp(bool allUsers) {
    int folder = allUsers ? CSIDL_PROGRAM_FILES : CSIDL_LOCAL_APPDATA;
    TempStr root = GetSpecialFolderTemp(folder, false);
    if (!root) {
        return nullptr;
    }
    return allUsers ? path::JoinTemp(root, kAppName) : path::JoinTemp(root, "Programs", kAppName);
}

static bool IsMissing(DWORD error) {
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
}

static bool CheckInstallDirectory(const char* dir, bool allowMissing) {
    if (!IsSiporaInstallPath(dir) || GetDriveTypeW(ToWStrTemp(str::DupTemp(dir, 3))) != DRIVE_FIXED) {
        return false;
    }
    // Reject directory junctions and symlinks at any level, including the install folder.
    for (TempStr p = str::DupTemp(dir); str::Len(p) > 3; p = path::GetDirTemp(p)) {
        DWORD attrs = GetFileAttributesW(ToWStrTemp(p));
        if (attrs == INVALID_FILE_ATTRIBUTES) {
            if (!allowMissing || !IsMissing(GetLastError())) {
                return false;
            }
        } else if (!(attrs & FILE_ATTRIBUTE_DIRECTORY) || (attrs & FILE_ATTRIBUTE_REPARSE_POINT)) {
            return false;
        }
    }
    return true;
}

bool IsSafeInstallFile(const char* path) {
    HANDLE file = CreateFileW(ToWStrTemp(path), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE |
                              FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return IsMissing(GetLastError());
    }
    BY_HANDLE_FILE_INFORMATION info{};
    BOOL ok = GetFileInformationByHandle(file, &info);
    CloseHandle(file);
    return ok && info.nNumberOfLinks == 1 &&
           !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}

static bool HasInstallMarker(const char* dir, bool allUsers) {
    TempStr marker = path::JoinTemp(dir, SIPORA_INSTALL_MARKER);
    if (!IsSafeInstallFile(marker) || !file::Exists(marker)) {
        return false;
    }
    TempStr expected = str::JoinTemp(SiporaInstallMarkerPrefix(allUsers), dir);
    if (file::GetSize(marker) != (i64)str::Len(expected)) {
        return false;
    }
    ByteSlice data = file::ReadFile(marker);
    bool matches = data.size() == str::Len(expected) && str::EqNI((const char*)data.data(), expected, data.size());
    data.Free();
    return matches;
}

bool IsOwnedInstallDirectory(const char* dir, bool allUsers) {
    TempStr registered = GetRegisteredInstallDirTemp(allUsers);
    if (!CheckInstallDirectory(dir, false) || !str::EqI(registered, dir) || !HasInstallMarker(dir, allUsers)) {
        return false;
    }
    TempStr exe = path::JoinTemp(dir, kExeName);
    return file::Exists(exe) && IsSafeInstallFile(exe);
}

bool IsEmptyInstallDirectory(const char* dir) {
    if (!CheckInstallDirectory(dir, true)) {
        return false;
    }
    WIN32_FIND_DATAW entry{};
    TempStr pattern = path::JoinTemp(dir, "*");
    HANDLE search = FindFirstFileW(ToWStrTemp(pattern), &entry);
    if (search == INVALID_HANDLE_VALUE) {
        return IsMissing(GetLastError());
    }
    bool empty = true;
    do {
        if (!str::Eq(entry.cFileName, L".") && !str::Eq(entry.cFileName, L"..")) {
            empty = false;
            break;
        }
    } while (FindNextFileW(search, &entry));
    empty = empty && GetLastError() == ERROR_NO_MORE_FILES;
    FindClose(search);
    return empty;
}

bool PrepareInstallDirectory(const char* dir, bool allUsers) {
    TempStr registered = GetRegisteredInstallDirTemp(allUsers);
    if (registered && !str::EqI(registered, dir)) {
        return false;
    }
    if (allUsers && !str::EqI(dir, GetDefaultSiporaInstallDirTemp(true))) {
        return false;
    }
    if (!CheckInstallDirectory(dir, true)) {
        return false;
    }
    if (HasInstallMarker(dir, allUsers)) {
        return IsSafeInstallFile(path::JoinTemp(dir, kExeName)) &&
               IsSafeInstallFile(path::JoinTemp(dir, SIPORA_INSTALL_PAYLOAD));
    }
    if (!IsEmptyInstallDirectory(dir) || !dir::CreateAll(dir) || !CheckInstallDirectory(dir, false)) {
        return false;
    }
    TempStr path = path::JoinTemp(dir, SIPORA_INSTALL_MARKER);
    HANDLE marker = CreateFileW(ToWStrTemp(path), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (marker == INVALID_HANDLE_VALUE) {
        return false;
    }
    TempStr contents = str::JoinTemp(SiporaInstallMarkerPrefix(allUsers), dir);
    DWORD written = 0;
    DWORD size = (DWORD)str::Len(contents);
    bool ok = WriteFile(marker, contents, size, &written, nullptr) && written == size;
    CloseHandle(marker);
    if (!ok) {
        file::Delete(path);
    }
    return ok;
}

static TempStr CreateSetupTempDir(const char* parent, const WCHAR* sddl) {
    GUID guid{};
    WCHAR id[40]{};
    if (!parent || FAILED(CoCreateGuid(&guid)) || !StringFromGUID2(guid, id, dimof(id))) {
        return nullptr;
    }
    TempStr dir = path::JoinTemp(parent, str::JoinTemp(SIPORA_SETUP_TEMP_PREFIX, ToUtf8Temp(id)));
    SECURITY_ATTRIBUTES security{sizeof(security)};
    if (sddl && !ConvertStringSecurityDescriptorToSecurityDescriptorW(
                    sddl, SDDL_REVISION_1, &security.lpSecurityDescriptor, nullptr)) {
        return nullptr;
    }
    BOOL created = CreateDirectoryW(ToWStrTemp(dir), security.lpSecurityDescriptor ? &security : nullptr);
    LocalFree(security.lpSecurityDescriptor);
    return created ? dir : nullptr;
}

static constexpr const WCHAR* kAdminSetupAcl = L"O:BAD:P(A;OICI;FA;;;BA)(A;OICI;FA;;;SY)";

static TempStr GetUninstallerTempRoot() {
    // An elevated worker must not run from a location selected by TEMP/TMP.
    int folder = IsProcessRunningElevated() ? CSIDL_PROGRAM_FILES : CSIDL_LOCAL_APPDATA;
    return NormalizeSiporaInstallDirTemp(GetSpecialFolderTemp(folder));
}

TempStr CreateSiporaUninstallerTempDir() {
    TempStr root = GetUninstallerTempRoot();
    if (!CheckInstallDirectory(root, false)) {
        return nullptr;
    }
    if (IsProcessRunningElevated()) {
        return CreateSetupTempDir(root, kAdminSetupAcl);
    }

    alignas(TOKEN_USER) BYTE data[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    DWORD size = 0;
    LPWSTR sid = nullptr;
    HANDLE h = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &h)) {
        return nullptr;
    }
    AutoCloseHandle token(h);
    if (!GetTokenInformation(token, TokenUser, data, sizeof(data), &size) ||
        !ConvertSidToStringSidW(((TOKEN_USER*)data)->User.Sid, &sid)) {
        return nullptr;
    }
    TempStr sddl = str::FormatTemp("O:%sD:P(A;OICI;FA;;;%s)(A;OICI;FA;;;SY)", ToUtf8Temp(sid), ToUtf8Temp(sid));
    LocalFree(sid);
    return CreateSetupTempDir(root, ToWStrTemp(sddl));
}

bool IsSiporaUninstallerTempDir(const char* dir) {
    if (!CheckInstallDirectory(dir, false) || !str::EqI(path::GetDirTemp(dir), GetUninstallerTempRoot())) {
        return false;
    }
    TempStr name = path::GetBaseNameTemp(dir);
    if (!str::StartsWith(name, SIPORA_SETUP_TEMP_PREFIX)) {
        return false;
    }
    const char* id = name + sizeof(SIPORA_SETUP_TEMP_PREFIX) - 1;
    GUID guid{};
    return str::Len(id) == 38 && SUCCEEDED(CLSIDFromString(ToWStrTemp(id), &guid));
}

char* GetInstallerLogPath() {
    const WCHAR* sddl = IsProcessRunningElevated() ? L"D:P(A;OICI;FA;;;BA)(A;OICI;FA;;;SY)" : nullptr;
    TempStr dir = CreateSetupTempDir(GetTempDirTemp(), sddl);
    return dir ? path::Join(dir, SIPORA_SETUP_LOG_FILE) : nullptr;
}

TempStr GetShortcutPathTemp(int csidl) {
    TempStr dir = GetSpecialFolderTemp(csidl, false);
    if (!dir) {
        return {};
    }
    TempStr lnkName = str::JoinTemp(kAppName, ".lnk");
    return path::JoinTemp(dir, lnkName);
}

void SetDefaultMsg() {
    SetMsg(gDefaultMsg, COLOR_MSG_WELCOME);
}

void InvalidateFrame() {
    HwndRepaintNow(gHwndFrame);
}

// This display is inspired by http://letteringjs.com/
typedef struct {
    // part that doesn't change
    char c;
    Color col, colShadow;
    float rotation;
    float dyOff; // displacement

    // part calculated during layout
    float dx, dy;
    float x;
} LetterInfo;

// clang-format off
LetterInfo gLetters[] = {
    {kAppName[0], gCol1, gCol1Shadow, -3.f, 0, 0, 0},
    {kAppName[1], gCol2, gCol2Shadow, 0.f, 0, 0, 0},
    {kAppName[2], gCol3, gCol3Shadow, 2.f, -2.f, 0, 0},
    {kAppName[3], gCol4, gCol4Shadow, 0.f, -2.4f, 0, 0},
    {kAppName[4], gCol5, gCol5Shadow, 0.f, 0, 0, 0},
    {kAppName[5], gCol4, gCol4Shadow, 2.3f, -1.4f, 0, 0},
    {kAppName[6], gCol3, gCol3Shadow, 0.f, -2.3f, 0, 0},
    {kAppName[7], gCol2, gCol2Shadow, 0.f, 3.f, 0, 0},
    {kAppName[8], gCol1, gCol1Shadow, 0.f, 0, 0, 0},
};
// clang-format on

#if 0
static char RandUppercaseLetter()
{
    // note: clearly, not random but seems to work ok anyway
    static char l = 'A' - 1;
    l++;
    if (l > 'Z')
        l = 'A';
    return l;
}

static void RandomizeLetters()
{
    for (int i = 0; i < dimof(gLetters); i++) {
        gLetters[i].c = RandUppercaseLetter();
    }
}
#endif

#define kSumatraLettersCount (dimof(gLetters))
static_assert(kSumatraLettersCount == sizeof(kAppName) - 1);

static void SetLettersSumatraUpTo(size_t n) {
    for (size_t i = 0; i < kSumatraLettersCount; i++) {
        char c = ' ';
        if (i < n) {
            c = kAppName[i];
        }
        gLetters[i].c = c;
    }
}

static void SetLettersSumatra() {
    SetLettersSumatraUpTo(kSumatraLettersCount);
}

// an animation that reveals letters one by one

// how long the animation lasts, in seconds
#define REVEALING_ANIM_DUR double(2)

static FrameTimeoutCalculator* gRevealingLettersAnim = nullptr;

int gRevealingLettersAnimLettersToShow;

#if 0 // SiporaPDF draws its own artwork (SiporaInstallerArt.h)
static void RevealingLettersAnimStart() {
    int framesPerSec = (int)(double(kSumatraLettersCount) / REVEALING_ANIM_DUR);
    gRevealingLettersAnim = new FrameTimeoutCalculator(framesPerSec);
    gRevealingLettersAnimLettersToShow = 0;
    SetLettersSumatraUpTo(0);
}
#endif

static void RevealingLettersAnimStop() {
    delete gRevealingLettersAnim;
    gRevealingLettersAnim = nullptr;
    SetLettersSumatra();
    InvalidateFrame();
}

static void RevealingLettersAnim() {
    if (gRevealingLettersAnim->ElapsedTotal() > REVEALING_ANIM_DUR) {
        RevealingLettersAnimStop();
        return;
    }
    DWORD timeOut = gRevealingLettersAnim->GetTimeoutInMilliseconds();
    if (timeOut != 0) {
        return;
    }
    SetLettersSumatraUpTo(++gRevealingLettersAnimLettersToShow);
    gRevealingLettersAnim->Step();
    InvalidateFrame();
}

void AnimStep() {
    if (gRevealingLettersAnim) {
        RevealingLettersAnim();
    }
}

#if 0 // SiporaPDF draws its own artwork (SiporaInstallerArt.h)
static void CalcLettersLayout(Graphics& g, Font* f, int dx) {
    static BOOL didLayout = FALSE;
    if (didLayout) {
        return;
    }

    LetterInfo* li;
    StringFormat sfmt;
    const float letterSpacing = -12.f;
    float totalDx = -letterSpacing; // counter last iteration of the loop
    WCHAR s[2]{};
    Gdiplus::PointF origin(0.f, 0.f);
    Gdiplus::RectF bbox;
    for (int i = 0; i < dimofi(gLetters); i++) {
        li = &gLetters[i];
        s[0] = li->c;
        g.MeasureString(s, 1, f, origin, &sfmt, &bbox);
        li->dx = bbox.Width;
        li->dy = bbox.Height;
        totalDx += li->dx;
        totalDx += letterSpacing;
    }

    float x = ((float)dx - totalDx) / 2.f;
    for (int i = 0; i < dimofi(gLetters); i++) {
        li = &gLetters[i];
        li->x = x;
        x += li->dx;
        x += letterSpacing;
    }
    RevealingLettersAnimStart();
    didLayout = TRUE;
}

static float DrawMessage(Graphics& g, const char* msg, float y, float dx, Color color) {
    TempWStr s = ToWStrTemp(msg);

    Font f(L"Impact", 16, FontStyleRegular);
    Gdiplus::RectF maxbox(0, y, dx, 0);
    Gdiplus::RectF bbox;
    g.MeasureString(s, -1, &f, maxbox, &bbox);

    bbox.X += (dx - bbox.Width) / 2.f;
    StringFormat sft;
    sft.SetAlignment(StringAlignmentCenter);
    if (trans::IsCurrLangRtl()) {
        sft.SetFormatFlags(StringFormatFlagsDirectionRightToLeft);
    }

    if (kDrawMsgTextShadow) {
        bbox.X--;
        bbox.Y++;
        SolidBrush b(Color(0xff, 0xff, 0xff));
        g.DrawString(s, -1, &f, bbox, &sft, &b);
        bbox.X++;
        bbox.Y--;
    }

    SolidBrush b(color);
    g.DrawString(s, -1, &f, bbox, &sft, &b);

    return bbox.Height;
}

static void DrawSumatraLetters(Graphics& g, Font* f, Font* fVer, float y) {
    LetterInfo* li;
    WCHAR s[2]{};
    for (int i = 0; i < dimofi(gLetters); i++) {
        li = &gLetters[i];
        s[0] = li->c;
        if (s[0] == ' ') {
            return;
        }

        g.RotateTransform(li->rotation, MatrixOrderAppend);
        if (kDrawTextShadow) {
            // draw shadow first
            SolidBrush b2(li->colShadow);
            Gdiplus::PointF o2(li->x - 3.f, y + 4.f + li->dyOff);
            g.DrawString(s, 1, f, o2, &b2);
        }

        SolidBrush b1(li->col);
        Gdiplus::PointF o1(li->x, y + li->dyOff);
        g.DrawString(s, 1, f, o1, &b1);
        g.RotateTransform(li->rotation, MatrixOrderAppend);
        g.ResetTransform();
    }

    // draw version number
    float x = gLetters[dimof(gLetters) - 1].x;
    g.TranslateTransform(x, y);
    g.RotateTransform(45.f);
    float x2 = 15;
    float y2 = -34;

    const WCHAR* ver_s = ToWStrTemp(SIPORA_RELEASE_VERSION);
    if (kDrawTextShadow) {
        SolidBrush b1(Color(0, 0, 0));
        g.DrawString(ver_s, -1, fVer, Gdiplus::PointF(x2 - 2, y2 - 1), &b1);
    }
    SolidBrush b2(Color(0xff, 0xff, 0xff));
    g.DrawString(ver_s, -1, fVer, Gdiplus::PointF(x2, y2), &b2);
    g.ResetTransform();
}

static void DrawFrame2(Graphics& g, Rect r, bool skipMessage) {
    g.SetCompositingQuality(CompositingQualityHighQuality);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPageUnit(Gdiplus::UnitPixel);

    Font f(L"Impact", 40, FontStyleRegular);
    CalcLettersLayout(g, &f, r.dx);

    Gdiplus::Color bgCol;
    bgCol.SetFromCOLORREF(kInstallerWinBgColor);
    SolidBrush bgBrush(bgCol);
    Gdiplus::Rect r2(ToGdipRect(r));
    r2.Inflate(1, 1);
    g.FillRectangle(&bgBrush, r2);

    Font f2(L"Impact", 16, FontStyleRegular);
    DrawSumatraLetters(g, &f, &f2, 18.f);

    if (skipMessage) {
        return;
    }

    float msgY = (float)(r.dy / 2);
    if (gMsg) {
        msgY += DrawMessage(g, gMsg, msgY, (float)r.dx, gMsgColor) + 5;
    }
    if (gMsgError) {
        DrawMessage(g, gMsgError, msgY, (float)r.dx, COLOR_MSG_FAILED);
    }
}
#endif

static void DrawFrame(HWND hwnd, HDC dc, PAINTSTRUCT*, bool skipMessage) {
    // TODO: cache bmp object?
    Graphics g(dc);
    Rect rc = ClientRect(hwnd);
    Bitmap bmp(rc.dx, rc.dy, &g);
    Graphics g2((Image*)&bmp);
    sipora::InstallerDrawFrame(g2, hwnd, rc, gBottomPartDy, skipMessage, gMsg, gMsgError, trans::IsCurrLangRtl());
    g.DrawImage(&bmp, 0, 0);
}

void OnPaintFrame(HWND hwnd, bool skipMessage) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    DrawFrame(hwnd, dc, &ps, skipMessage);
    EndPaint(hwnd, &ps);
}
