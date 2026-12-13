#include "utils/BaseUtil.h"
#include "utils/FileUtil.h"
#include "utils/Log.h"
#include "utils/WinDynCalls.h"
#include "SiporaArchiveLimits.h"
#include "SiporaInstall.h"
#include "SiporaLzsaEntryName.h"

// must be last due to assert() over-write
#include "utils/UtAssert.h"

// in src/util/tests/UtilTests.cpp
extern void BaseUtils_UnitTests();

// in src/UnitTests.cpp
extern void SumatraPDF_UnitTests();

extern void BaseUtilTest();
extern void ByteOrderTests();
extern void CryptoUtilTest();
extern void CssParser_UnitTests();
extern void DictTest();
extern void FileUtilTest();
extern void HtmlPrettyPrintTest();
extern void HtmlPullParser_UnitTests();
extern void JsonTest();
extern void SettingsUtilTest();
extern void SimpleLogTest();
extern void SquareTreeTest();
extern void StrFormatTest();
extern void StrTest();
extern void TrivialHtmlParser_UnitTests();
extern void VecTest();
extern void WinUtilTest();
extern void StrFormatTest();
extern void StrVecTest();

void MaybeDelayedWarningNotification(const char*, ...) {
    // a stub to make this compile
}

static void TestSiporaIdentity() {
    utassert(SiporaDefaultInstallForAllUsers(false, false));
    utassert(SiporaDefaultInstallForAllUsers(false, true));
    utassert(SiporaDefaultInstallForAllUsers(true, true));
    utassert(!SiporaDefaultInstallForAllUsers(true, false));
    utassert(IsSiporaInstallPath(R"(C:\Apps\SiporaPDF)"));
    utassert(IsSiporaInstallPath(R"(d:\Portable Apps\SiporaPDF)"));
    utassert(!IsSiporaInstallPath(nullptr));
    utassert(!IsSiporaInstallPath(R"(C:\)"));
    utassert(!IsSiporaInstallPath(R"(C:relative)"));
    utassert(!IsSiporaInstallPath(R"(\\server\share\SiporaPDF)"));
    utassert(!IsSiporaInstallPath(R"(\\?\C:\Apps\SiporaPDF)"));
    utassert(!IsSiporaInstallPath(R"(C:\Apps\SiporaPDF:stream)"));
    utassert(!IsSiporaInstallPath(R"(C:\Apps\..\SiporaPDF)"));
    utassert(!IsSiporaInstallPath(R"(C:\Apps\SiporaPDF.)"));
    utassert(str::Eq(SiporaInstallMarkerPrefix(false), "SiporaPDF installation v1 user\n"));
    utassert(str::Eq(SiporaInstallMarkerPrefix(true), "SiporaPDF installation v1 machine\n"));
    utassert(str::Eq(SiporaProgIdTemp(".pdf"), "SiporaPDF.pdf"));
    utassert(str::Eq(SiporaProgIdTemp(".epub"), "SiporaPDF.epub"));
    TempStr version = str::FormatTemp(SIPORA_BUILD_INFO_FORMAT, "x64", "0123456789012345678901234567890123456789", "1.27.0");
    utassert(str::Eq(version, "SiporaPDF " SIPORA_RELEASE_VERSION " (Windows x64)\r\n"
                             "Build 0123456789012345678901234567890123456789\r\n"
                             "Upstream SumatraPDF 3.6.1 + 3.6 maintenance fixes (ee062cec54)\r\n"
                             "MuPDF 1.27.0\r\n"));
}

static void TestMissingInstallPath() {
    GUID guid{};
    WCHAR name[40]{};
    utassert(SUCCEEDED(CoCreateGuid(&guid)));
    utassert(StringFromGUID2(guid, name, dimof(name)));
    TempStr temp = GetTempFilePathTemp();
    utassert(temp);
    TempStr missing = path::JoinTemp(temp, ToUtf8Temp(name), "SiporaPDF");
    utassert(!dir::Exists(missing));
    TempStr normalized = path::NormalizeTemp(missing);
    utassert(IsSiporaInstallPath(normalized));
    utassert(str::EqI(normalized, missing));
}

static void TestSetupLogEncoding() {
    TempStr path = GetTempFilePathTemp("spl");
    utassert(path);
    if (!path) {
        return;
    }
    defer { file::Delete(path); };
    const char* header = "SiporaPDF setup log test\n";
    const char* details = "UTF-8: \xE2\x98\x83\r\n";
    const char* expected = "\xEF\xBB\xBF" "SiporaPDF setup log test\r\nUTF-8: \xE2\x98\x83\r\n";
    StartLogToFile(path, true);
    log(header);
    log(details);
    StopLogToFile();
    log("Log file closed\n");
    ByteSlice streamed = file::ReadFile(path);
    utassert(streamed.size() == str::Len(expected) && memcmp(streamed.data(), expected, streamed.size()) == 0);
    streamed.Free();

    utassert(WriteCurrentLogToFile(path, header));
    ByteSlice saved = file::ReadFile(path);
    const char* savedExpected = "\xEF\xBB\xBF" "SiporaPDF setup log test\r\nUTF-8: \xE2\x98\x83\r\nLog file closed\r\n";
    utassert(saved.size() == str::Len(savedExpected) && memcmp(saved.data(), savedExpected, saved.size()) == 0);
    saved.Free();
}

static void TestArchiveBudget() {
    using Limits = SiporaArchiveBudget;
    Limits eager(true);
    utassert(!eager.Add(UINT64_MAX));
    utassert(eager.Add(Limits::MaxEagerBytes));
    utassert(!eager.Add(1));
    utassert(eager.Add(0));

    Limits indexed(false);
    uint64_t count = Limits::MaxIndexedBytes / Limits::MaxMemberBytes;
    for (uint64_t i = 0; i < count; ++i) {
        utassert(indexed.Add(Limits::MaxMemberBytes));
    }
    utassert(!indexed.Add(1));
    utassert(indexed.Add(0));

    Limits entryCount(false);
    bool allFit = true;
    for (uint32_t i = 0; i < Limits::MaxEntries; ++i) {
        allFit &= entryCount.Add(0);
    }
    utassert(allFit);
    utassert(!entryCount.Add(0));
}

static void TestLzsaEntryNames() {
    const char* safe[] = {"libmupdf.dll", "sub/Read Me.txt", R"(sub\deeper/file..txt)", ".metadata",
                          "dir/COM10.bin", "sub/\xE2\x98\x83.txt"};
    for (const char* name : safe) {
        utassert(lzma::IsSafeEntryName(name, str::Len(name)));
    }

    const char* unsafe[] = {
        "", ".", "..", "/file", R"(\file)", "../file", R"(sub\..\file)", "sub/./file", "sub//file", "sub/",
        "sub/.. /file", "sub/file.", "sub/file ", "C:relative", R"(C:\absolute)", "file:stream", R"(\\host\share\file)",
        R"(\\?\C:\file)", R"(\\.\NUL)", "sub/NuL.txt", "CON .txt", "aux", "sub/LPT9.bin",
        "COM\xC2\xB2.txt", "CONOUT$", "sub/a\tb", "sub/bad?.txt",
    };
    for (const char* name : unsafe) {
        utassert(!lzma::IsSafeEntryName(name, str::Len(name)));
    }
    constexpr char embeddedNul[] = "file\0hidden";
    utassert(!lzma::IsSafeEntryName(embeddedNul, sizeof(embeddedNul) - 1));
}

int main(int, char**) {
    printf("Running unit tests\n");

    InitDynCalls();
    BaseUtilTest();
    ByteOrderTests();
    CryptoUtilTest();
    CssParser_UnitTests();
    DictTest();
    FileUtilTest();
    HtmlPrettyPrintTest();
    HtmlPullParser_UnitTests();
    JsonTest();
    SettingsUtilTest();
    SimpleLogTest();
    SquareTreeTest();
    StrFormatTest();
    StrTest();
    StrVecTest();
    TrivialHtmlParser_UnitTests();
    VecTest();
    WinUtilTest();
    SumatraPDF_UnitTests();
    TestSiporaIdentity();
    TestMissingInstallPath();
    TestSetupLogEncoding();
    TestArchiveBudget();
    TestLzsaEntryNames();

    int res = utassert_print_results();
    DestroyTempAllocator();
    return res;
}
