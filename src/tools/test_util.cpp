#include "utils/BaseUtil.h"
#include "utils/FileUtil.h"
#include "utils/WinUtil.h"
#include "utils/Log.h"
#include "utils/WinDynCalls.h"
#include "SiporaArchiveLimits.h"
#include "SiporaInstall.h"
#include "SiporaLzsaEntryName.h"
#include "SiporaKf8Index.h"
#include "SiporaCacheSwitch.h"
#include "SiporaPastePaths.h"
#include "SiporaPackageRestart.h"
#include "utils/SettingsUtil.h"
#define INCLUDE_SETTINGSSTRUCTS_METADATA
#include "Settings.h"
#include "SiporaDocCopies.h"
#include "SiporaHomeOrder.h"
#include "DisplayMode.h"
#include "SiporaPresentationLayout.h"
#include "SiporaSidebarWidth.h"
#include "SiporaReadingState.h"
#include "Flags.h"
#include "SiporaJumpListTasks.h"
#include "utils/CmdLineArgsIter.h"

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

static bool Kf8StrIs(const str::Str& s, const char* expected) {
    return s.size() == str::Len(expected) && memeq(s.Get(), expected, s.size());
}

struct Kf8TestMapper : kf8::UrlMapper {
    bool Map(const kf8::Url& url, str::Str& out) override {
        if (url.kind != kf8::UrlKind::Embed) {
            return false;
        }
        out.AppendFmt("res%u", url.a);
        return true;
    }
};

struct Kf8ExpandingMapper : kf8::UrlMapper {
    bool Map(const kf8::Url&, str::Str& out) override {
        for (int i = 0; i < 300; i++) {
            out.AppendChar('i');
        }
        return true;
    }
};

// Inputs crafted to make the KF8 reader slow or large; each must finish quickly.
static void TestKf8Limits() {
    // "kindle:" over and over with no URL terminator, then a URL
    {
        str::Str s;
        for (int i = 0; i < 1024 * 1024; i++) {
            s.Append("kindle:");
        }
        s.Append("kindle:embed:0001\"");
        Kf8TestMapper mapper;
        str::Str out;
        utassert(kf8::ReplaceUrls(s.Get(), s.size(), &mapper, out, s.size()));
        utassert(out.size() == s.size() - 13 && str::EndsWith(out.Get(), "kindle:res1\""));
        out.Reset();
        utassert(!kf8::ReplaceUrls(s.Get(), s.size(), &mapper, out, 1000) && out.size() <= 1000);
    }
    // short links that expand a lot
    {
        str::Str s;
        for (int i = 0; i < 200 * 1000; i++) {
            s.Append("kindle:pos:fid:0:off:1 ");
        }
        Kf8ExpandingMapper mapper;
        str::Str out;
        utassert(!kf8::ReplaceUrls(s.Get(), s.size(), &mapper, out, 8 * 1024 * 1024));
        utassert(out.size() <= 8 * 1024 * 1024 + 300);
    }
    // link targets after a long run of start tags that do not end
    {
        str::Str html;
        html.Append("<html><body id=\"top\">");
        for (int i = 0; i < 32 * 1024; i++) {
            html.Append("<a");
        }
        size_t runEnd = html.size();
        for (int i = 0; i < 64 * 1024; i++) {
            html.AppendChar('x');
        }
        html.Append("</body></html>");
        Vec<kf8::IdAnchor> anchors;
        utassert(kf8::FindIdAnchors(html.Get(), html.size(), anchors, 1000) && anchors.size() == 1);
        bool none = true;
        for (int i = 0; i < 100 * 1000; i++) {
            str::Str id;
            // "top" is more than 64 KiB before the end of the run
            none &= !kf8::AnchorId(html.Get(), anchors, runEnd, id);
        }
        utassert(none);
        str::Str id;
        utassert(kf8::AnchorId(html.Get(), anchors, runEnd - 64 * 1024, id) && Kf8StrIs(id, "top"));
    }
    // parts found by position: empty parts, gaps, and the largest number of parts
    {
        Vec<kf8::Part*> parts;
        const u32 ranges[][2] = {{0, 10}, {10, 10}, {10, 20}, {25, 30}};
        for (const auto& r : ranges) {
            kf8::Part* p = new kf8::Part();
            p->start = r[0];
            p->end = r[1];
            parts.Append(p);
        }
        utassert(kf8::FindPart(parts, 0) == 0 && kf8::FindPart(parts, 9) == 0);
        utassert(kf8::FindPart(parts, 10) == 2 && kf8::FindPart(parts, 19) == 2);
        utassert(kf8::FindPart(parts, 20) == -1 && kf8::FindPart(parts, 24) == -1);
        utassert(kf8::FindPart(parts, 27) == 3 && kf8::FindPart(parts, 30) == -1);
        DeleteVecMembers(parts);
        for (u32 i = 0; i < (u32)kf8::kMaxParts; i++) {
            kf8::Part* p = new kf8::Part();
            p->start = 2 * i;
            p->end = 2 * i + 1;
            parts.Append(p);
        }
        bool found = true;
        for (u32 k = 0; k < 1024 * 1024; k++) {
            u32 i = k % (u32)kf8::kMaxParts;
            found &= kf8::FindPart(parts, 2 * i) == (int)i && kf8::FindPart(parts, 2 * i + 1) == -1;
        }
        utassert(found);
        DeleteVecMembers(parts);
    }
    // aid values from CNCX selectors are limited in length
    {
        str::Str sel;
        sel.Append("P-//*[@aid='");
        for (int i = 0; i < 256; i++) {
            sel.AppendChar('a');
        }
        sel.Append("']");
        str::Str aid;
        utassert(kf8::AidFromSelector(sel.Get(), sel.size(), aid) && aid.size() == 256);
        sel.InsertAt(12, 'a');
        aid.Reset();
        utassert(!kf8::AidFromSelector(sel.Get(), sel.size(), aid));
    }
    // fragments inserted far from any tag (at the end, so that nothing is
    // moved), and a costly search for the aid of the element a fragment
    // belongs to, use up the work budget
    {
        str::Str flow;
        flow.Append("<html><body aid=\"0\">");
        for (int i = 0; i < 128 * 1024; i++) {
            flow.AppendChar('x');
        }
        Vec<kf8::Skeleton> skeletons;
        kf8::Skeleton sk;
        sk.fragmentCount = (u32)kf8::kMaxIndexEntries;
        sk.len = (u32)flow.size();
        skeletons.Append(sk);
        Vec<kf8::Fragment*> fragments;
        for (size_t i = 0; i < kf8::kMaxIndexEntries; i++) {
            kf8::Fragment* f = new kf8::Fragment();
            f->insertPos = (u32)flow.size();
            f->aid.Append("0");
            fragments.Append(f);
        }
        Vec<kf8::Part*> parts;
        Vec<int> fragmentPart;
        ByteSlice d((const u8*)flow.Get(), flow.size());
        utassert(!kf8::BuildParts(d, skeletons, fragments, parts, fragmentPart));
        DeleteVecMembers(parts);
        DeleteVecMembers(fragments);
        fragmentPart.Reset();

        // aid="..." matches the first 256 bytes of the aid at every fifth byte
        str::Str aid;
        for (int i = 0; i < 51; i++) {
            aid.Append("aid=\"");
        }
        aid.AppendChar('a');
        flow.Reset();
        flow.Append("<p ");
        for (int i = 0; i < 400 * 1000; i++) {
            flow.Append("aid=\"");
        }
        flow.Append(" aid=\"");
        flow.Append(aid);
        flow.Append("\"></p>");
        skeletons[0].fragmentCount = 1;
        skeletons[0].len = (u32)flow.size();
        kf8::Fragment* f = new kf8::Fragment();
        f->insertPos = 1;
        f->aid.Append(aid);
        fragments.Append(f);
        ByteSlice d2((const u8*)flow.Get(), flow.size());
        utassert(!kf8::BuildParts(d2, skeletons, fragments, parts, fragmentPart));
        DeleteVecMembers(parts);
        DeleteVecMembers(fragments);
    }
}

static void TestKf8Index() {
    // variable-width integers
    {
        const u8 one[] = {0x85};
        const u8 two[] = {0x02, 0xAC};
        const u8 open[] = {0x02, 0x2C};
        const u8 tooLong[] = {0x01, 0x01, 0x01, 0x01, 0x01, 0x81};
        size_t pos = 0;
        u32 v = 0;
        utassert(kf8::ReadVwi(one, sizeof(one), pos, v) && v == 5 && pos == 1);
        pos = 0;
        utassert(kf8::ReadVwi(two, sizeof(two), pos, v) && v == 300 && pos == 2);
        pos = 0;
        utassert(!kf8::ReadVwi(open, sizeof(open), pos, v));
        pos = 0;
        utassert(!kf8::ReadVwi(tooLong, sizeof(tooLong), pos, v));
    }
    // base-32 numbers and Kindle URLs
    {
        u32 v = 0;
        utassert(kf8::ParseBase32("0001", 4, v) && v == 1);
        utassert(kf8::ParseBase32("00ON", 4, v) && v == 791);
        utassert(kf8::ParseBase32("v", 1, v) && v == 31);
        utassert(!kf8::ParseBase32("W", 1, v));
        utassert(!kf8::ParseBase32("", 0, v));
        utassert(!kf8::ParseBase32("VVVVVVVV", 8, v));

        const char* s = "kindle:embed:0003?mime=image/jpg\" x";
        kf8::Url url = kf8::ParseUrl(s, s + str::Len(s));
        utassert(url.kind == kf8::UrlKind::Embed && url.a == 3 && url.len == 32);
        s = "kindle:flow:0001?mime=text/css)";
        url = kf8::ParseUrl(s, s + str::Len(s));
        utassert(url.kind == kf8::UrlKind::Flow && url.a == 1 && url.len == 30);
        s = "kindle:pos:fid:0007:off:0000000314\"";
        url = kf8::ParseUrl(s, s + str::Len(s));
        utassert(url.kind == kf8::UrlKind::Pos && url.a == 7 && url.b == 3108);
        s = "kindle:pos:fid:00X1:off:0001";
        url = kf8::ParseUrl(s, s + str::Len(s));
        utassert(url.kind == kf8::UrlKind::None);
        s = "kindle:embed:";
        url = kf8::ParseUrl(s, s + str::Len(s));
        utassert(url.kind == kf8::UrlKind::None);
    }
    // style sheet media blocks
    {
        const char* css =
            "a{}@media amzn-kf8{b{c:d}}@media amzn-mobi{e{}}/* @media x{ */f{content:\"}\"}"
            "@media screen and (max-width:1px){g{}}@media only screen, print{h{}}";
        str::Str out;
        kf8::UnwrapMediaBlocks(css, str::Len(css), out);
        utassert(Kf8StrIs(out, "a{}b{c:d}\n/* @media x{ */f{content:\"}\"}h{}\n"));
        out.Reset();
        const char* open = "a{}@media all{b{";
        kf8::UnwrapMediaBlocks(open, str::Len(open), out);
        utassert(Kf8StrIs(out, "a{}b{\n"));
    }
    // fragments inserted into skeletons
    {
        const char* skel = "<html><body aid=\"0\"></body></html>";
        str::Str flow;
        flow.Append(skel);
        flow.Append("<p>Hi</p>");
        Vec<kf8::Skeleton> skeletons;
        kf8::Skeleton sk;
        sk.fragmentCount = 1;
        sk.pos = 0;
        sk.len = (u32)str::Len(skel);
        skeletons.Append(sk);
        kf8::Fragment f;
        f.insertPos = 20;
        f.len = 9;
        f.aid.Append("0");
        Vec<kf8::Fragment*> fragments;
        fragments.Append(&f);
        Vec<kf8::Part*> parts;
        Vec<int> fragmentPart;
        ByteSlice d((const u8*)flow.Get(), flow.size());
        utassert(kf8::BuildParts(d, skeletons, fragments, parts, fragmentPart));
        utassert(parts.size() == 1 && fragmentPart.size() == 1 && fragmentPart[0] == 0);
        utassert(Kf8StrIs(parts[0]->html, "<html><body aid=\"0\"><p>Hi</p></body></html>"));
        utassert(parts[0]->start == 0 && parts[0]->end == flow.size());
        DeleteVecMembers(parts);
        fragmentPart.Reset();
        // an insert position inside a tag falls back to the element's content
        f.insertPos = 10;
        utassert(kf8::BuildParts(d, skeletons, fragments, parts, fragmentPart));
        utassert(parts.size() == 1 && Kf8StrIs(parts[0]->html, "<html><body aid=\"0\"><p>Hi</p></body></html>"));
        DeleteVecMembers(parts);
        fragmentPart.Reset();
        // fragment beyond the flow
        f.insertPos = 20;
        f.len = 100;
        utassert(!kf8::BuildParts(d, skeletons, fragments, parts, fragmentPart));
        DeleteVecMembers(parts);
        fragmentPart.Reset();
        // more fragments claimed than exist
        f.len = 9;
        skeletons[0].fragmentCount = 2;
        utassert(!kf8::BuildParts(d, skeletons, fragments, parts, fragmentPart));
        DeleteVecMembers(parts);
    }
    // index records
    {
        u8 header[80]{};
        memcpy(header, "INDX", 4);
        header[7] = 56; // header length
        header[27] = 1; // data records
        header[55] = 1; // CNCX records
        u8 tagx[] = {'T', 'A', 'G', 'X', 0, 0, 0, 24, 0, 0, 0, 1, 1, 1, 0x01, 0, 6, 2, 0x02, 0, 0, 0, 0, 1};
        memcpy(header + 56, tagx, sizeof(tagx));
        u8 data[64]{};
        memcpy(data, "INDX", 4);
        data[7] = 28;
        u8 entries[] = {2, 'A', 'B', 0x03, 0x85, 0x81, 0x82, 1, 'C', 0x01, 0x02, 0xAC};
        memcpy(data + 28, entries, sizeof(entries));
        size_t idxt = 28 + sizeof(entries);
        memcpy(data + idxt, "IDXT", 4);
        data[idxt + 5] = 28;
        data[idxt + 7] = 35;
        data[23] = (u8)idxt;
        data[27] = 2;
        u8 cncx[] = {0x85, 'H', 'e', 'l', 'l', 'o'};
        ByteSlice hdr(header, sizeof(header));
        ByteSlice dat(data, idxt + 8);
        ByteSlice cnc(cncx, sizeof(cncx));
        u32 nData = 0;
        u32 nCncx = 0;
        utassert(kf8::ReadIndexHeader(hdr, &nData, &nCncx) && nData == 1 && nCncx == 1);
        {
            kf8::Index idx;
            utassert(kf8::ParseIndex(hdr, &dat, 1, &cnc, 1, idx));
            utassert(idx.Count() == 2);
            size_t n = 0;
            const char* name = idx.Name(0, &n);
            utassert(n == 2 && memeq(name, "AB", 2));
            utassert(idx.Value(0, 1, 0, 0) == 5);
            const u32* v = nullptr;
            utassert(idx.Values(0, 6, &v) == 2 && v[0] == 1 && v[1] == 2);
            utassert(idx.Value(1, 1, 0, 0) == 300);
            utassert(idx.Value(1, 6, 0, 99) == 99);
            str::Str s;
            utassert(idx.CncxString(0, s, 100) && Kf8StrIs(s, "Hello"));
            s.Reset();
            utassert(idx.CncxString(0, s, 3) && Kf8StrIs(s, "Hel"));
            s.Reset();
            utassert(!idx.CncxString(0x10000, s, 100));
            utassert(!idx.CncxString(2, s, 100));
        }
        {
            // a CNCX string is cut at a UTF-8 character boundary
            const u8 utf8[] = {0x84, 'a', 0xC3, 0xA9, 'b'};
            kf8::Index idx;
            idx.cncx.Append(ByteSlice(utf8, sizeof(utf8)).Clone());
            str::Str s;
            utassert(idx.CncxString(0, s, 2) && Kf8StrIs(s, "a"));
            s.Reset();
            utassert(idx.CncxString(0, s, 3) && Kf8StrIs(s, "a\xC3\xA9"));
        }
        {
            // entry offsets outside the record
            data[idxt + 7] = 200;
            kf8::Index idx;
            utassert(!kf8::ParseIndex(hdr, &dat, 1, &cnc, 1, idx));
            data[idxt + 7] = 35;
        }
        {
            // more entries than the IDXT holds
            data[27] = 200;
            kf8::Index idx;
            utassert(!kf8::ParseIndex(hdr, &dat, 1, &cnc, 1, idx));
            data[27] = 2;
        }
        {
            // a value that runs past its entry
            data[28 + 6] = 0x02;
            kf8::Index idx;
            utassert(!kf8::ParseIndex(hdr, &dat, 1, &cnc, 1, idx));
            data[28 + 6] = 0x82;
        }
        {
            // truncated header
            ByteSlice shortHdr(header, 60);
            kf8::Index idx;
            utassert(!kf8::ParseIndex(shortHdr, &dat, 1, &cnc, 1, idx));
        }
    }
    // link targets and markup rewriting
    {
        const char* html = "<html><body><h2 id=\"s1\">T</h2><p aid=\"X1\">p</p><p>q</p></body></html>";
        size_t len = str::Len(html);
        str::Str id;
        utassert(kf8::TargetId(html, len, 12, id) && Kf8StrIs(id, "s1"));
        id.Reset();
        utassert(kf8::TargetId(html, len, 30, id) && Kf8StrIs(id, "aid-X1"));
        id.Reset();
        utassert(kf8::TargetId(html, len, 24, id) && Kf8StrIs(id, "s1"));
        id.Reset();
        utassert(kf8::TargetId(html, len, 46, id) && Kf8StrIs(id, "aid-X1"));
        id.Reset();
        utassert(!kf8::TargetId(html, len, 0, id));
        utassert(!kf8::TargetId(html, len, len + 1, id));

        const char* doc =
            "<html><head><title>x</title></head><body aid=\"0\"><style>@media amzn-kf8{p{color:red}}</style>"
            "<p id=\"a\" aid=\"1\">t</p><img src=\"kindle:embed:0002?mime=image/jpg\"/></body></html>";
        str::Str out;
        utassert(kf8::RewriteMarkup(doc, str::Len(doc), "width=600, height=800", out, 1000));
        utassert(
            Kf8StrIs(out,
                     "<html><head><meta name=\"viewport\" content=\"width=600, height=800\"/><title>x</title></head>"
                     "<body id=\"aid-0\" aid=\"0\"><style>p{color:red}\n</style><p id=\"a\" aid=\"1\">t</p>"
                     "<img src=\"kindle:embed:0002?mime=image/jpg\"/></body></html>"));
        Kf8TestMapper mapper;
        str::Str replaced;
        utassert(kf8::ReplaceUrls(out.Get(), out.size(), &mapper, replaced, 1000));
        utassert(str::Find(replaced.Get(), "<img src=\"res2\"/>") != nullptr);
        utassert(str::Find(replaced.Get(), "kindle:") == nullptr);
        // no second viewport when the document has one
        const char* fixed = "<html><head><meta name=\"viewport\" content=\"width=1, height=1\"/></head></html>";
        out.Reset();
        utassert(kf8::RewriteMarkup(fixed, str::Len(fixed), "width=600, height=800", out, 1000));
        utassert(Kf8StrIs(out, fixed));
        // unterminated tags and comments are copied as they are
        const char* broken = "<p>a<!-- b <div aid=\"2\"";
        out.Reset();
        utassert(kf8::RewriteMarkup(broken, str::Len(broken), nullptr, out, 1000));
        utassert(Kf8StrIs(out, broken));
        // output limit
        out.Reset();
        utassert(!kf8::RewriteMarkup(doc, str::Len(doc), "width=600, height=800", out, 100));

        // link targets come from markup only, not from comments or style sheets
        const char* hidden = "<p><!-- <i id=\"c\"> --><style>p{content:\"<b id='s'>\"}</style><b id=\"t\">x</b></p>";
        Vec<kf8::IdAnchor> anchors;
        utassert(kf8::FindIdAnchors(hidden, str::Len(hidden), anchors, 10) && anchors.size() == 1);
        id.Reset();
        utassert(kf8::AnchorId(hidden, anchors, str::Len(hidden), id) && Kf8StrIs(id, "t"));
        anchors.Reset();
        utassert(!kf8::FindIdAnchors(html, len, anchors, 1));
    }
    TestKf8Limits();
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

static void TestExtendedCacheSwitch() {
    // on at start unless PageCacheEnabled = false
    ExtendedCacheSwitch s = ExtendedCacheAtStart(true);
    utassert(s.savedEnabled && !s.offThisRun);
    // ticking the Options checkbox turns the cache off for this run only
    utassert(ExtendedCacheFromOptions(s, true));
    utassert(s.savedEnabled && s.offThisRun);
    // unticking it turns the cache on again
    utassert(ExtendedCacheFromOptions(s, false));
    utassert(s.savedEnabled && !s.offThisRun);
    // OK with an unchanged checkbox changes nothing
    utassert(!ExtendedCacheFromOptions(s, false));
    utassert(s.savedEnabled && !s.offThisRun);

    // PageCacheEnabled = false: off at start, so the checkbox starts ticked
    s = ExtendedCacheAtStart(false);
    utassert(!s.savedEnabled && s.offThisRun);
    // OK with the checkbox still ticked keeps the permanent setting
    utassert(!ExtendedCacheFromOptions(s, true));
    utassert(!s.savedEnabled && s.offThisRun);
    // unticking clears the permanent setting and turns the cache on
    utassert(ExtendedCacheFromOptions(s, false));
    utassert(s.savedEnabled && !s.offThisRun);
    // ticking it after that is for this run only
    utassert(ExtendedCacheFromOptions(s, true));
    utassert(s.savedEnabled && s.offThisRun);

    // settings file reloaded with the setting unchanged: the run state is kept
    utassert(!ExtendedCacheOnReload(s, true));
    utassert(s.savedEnabled && s.offThisRun);
    // PageCacheEnabled set to false while the cache is already off for this run
    utassert(!ExtendedCacheOnReload(s, false));
    utassert(!s.savedEnabled && s.offThisRun);
    // set back to true: the cache comes on
    utassert(ExtendedCacheOnReload(s, true));
    utassert(s.savedEnabled && !s.offThisRun);
    // set to false while the cache is on: it goes off
    utassert(ExtendedCacheOnReload(s, false));
    utassert(!s.savedEnabled && s.offThisRun);
}

static bool PastedLineIs(const char* line, const char* expected) {
    TempStr path = PastedLineToPathTemp(line);
    if (!expected) {
        return path == nullptr;
    }
    return path && str::Eq(path, expected);
}

static void TestPastedPaths() {
    // one line to a path, without the file system
    utassert(PastedLineIs(R"(C:\dir\file.pdf)", R"(C:\dir\file.pdf)"));
    utassert(PastedLineIs("  \"C:\\dir\\a b.pdf\"\t", R"(C:\dir\a b.pdf)"));
    utassert(PastedLineIs("C:/dir/file.pdf", R"(C:\dir\file.pdf)"));
    utassert(PastedLineIs(R"(\\server\share\dir\file.pdf)", R"(\\server\share\dir\file.pdf)"));
    utassert(PastedLineIs("\"\\\\server\\share\\file.pdf\"", R"(\\server\share\file.pdf)"));
    utassert(PastedLineIs("//server/share/file.pdf", R"(\\server\share\file.pdf)"));
    utassert(PastedLineIs("file:///C:/dir/a%20b.pdf", R"(C:\dir\a b.pdf)"));
    utassert(PastedLineIs("FILE:///c:/dir/file.pdf#page=2", R"(c:\dir\file.pdf)"));
    utassert(PastedLineIs("file:/C:/file.pdf", R"(C:\file.pdf)"));
    utassert(PastedLineIs("file://localhost/C:/file.pdf", R"(C:\file.pdf)"));
    utassert(PastedLineIs("file://server/share/a%20b.pdf", R"(\\server\share\a b.pdf)"));
    utassert(PastedLineIs("file:////server/share/file.pdf", R"(\\server\share\file.pdf)"));
    utassert(PastedLineIs("file://///server/share/file.pdf", R"(\\server\share\file.pdf)"));
    utassert(PastedLineIs("file:///C:/caf%C3%A9%23.pdf", "C:\\caf\xC3\xA9#.pdf"));
    // invisible marks round a path copied from a file's Properties dialog
    utassert(PastedLineIs("\xE2\x80\xAA" R"(C:\dir\file.pdf)" "\xE2\x80\xAC", R"(C:\dir\file.pdf)"));
    // relative paths, bare names and other text
    utassert(PastedLineIs(nullptr, nullptr));
    utassert(PastedLineIs("", nullptr));
    utassert(PastedLineIs("\"\"", nullptr));
    utassert(PastedLineIs("file.pdf", nullptr));
    utassert(PastedLineIs(R"(dir\file.pdf)", nullptr));
    utassert(PastedLineIs(R"(.\file.pdf)", nullptr));
    utassert(PastedLineIs("../file.pdf", nullptr));
    utassert(PastedLineIs(R"(\dir\file.pdf)", nullptr));
    utassert(PastedLineIs("C:file.pdf", nullptr));
    utassert(PastedLineIs("\"C:\\dir\\file.pdf", nullptr));
    utassert(PastedLineIs("See C:\\dir\\file.pdf", nullptr));
    utassert(PastedLineIs("https://example.com/file.pdf", nullptr));
    // device paths, alternate data streams, incomplete UNC paths, URLs without a drive
    utassert(PastedLineIs(R"(\\?\C:\dir\file.pdf)", nullptr));
    utassert(PastedLineIs(R"(\\.\C:\dir\file.pdf)", nullptr));
    utassert(PastedLineIs(R"(C:\dir\file.pdf:stream)", nullptr));
    utassert(PastedLineIs(R"(\\server)", nullptr));
    utassert(PastedLineIs(R"(\\server\)", nullptr));
    utassert(PastedLineIs("file:///home/file.pdf", nullptr));
    utassert(PastedLineIs("file:file.pdf", nullptr));
    utassert(PastedLineIs("file:///C:/file.pdf%00.txt", nullptr));

    // whole texts, with files made here
    GUID guid{};
    WCHAR name[40]{};
    utassert(SUCCEEDED(CoCreateGuid(&guid)));
    utassert(StringFromGUID2(guid, name, dimof(name)));
    char* dir = str::Dup(path::JoinTemp(GetTempDirTemp(), ToUtf8Temp(name)));
    char* sub = str::Dup(path::JoinTemp(dir, "sub"));
    char* a = str::Dup(path::JoinTemp(dir, "a.pdf"));
    char* b = str::Dup(path::JoinTemp(dir, "b c.pdf"));
    utassert(dir::Create(dir) && dir::Create(sub));
    utassert(file::WriteFile(a, ToByteSlice("%PDF-1.4")) && file::WriteFile(b, ToByteSlice("%PDF-1.4")));
    TempStr aSlashes = str::DupTemp(a);
    str::TransCharsInPlace(aSlashes, "\\", "/");
    TempStr bSlashes = str::DupTemp(b);
    str::TransCharsInPlace(bSlashes, "\\", "/");

    StrVec paths;
    utassert(ParsePastedFilePaths(a, paths) && paths.Size() == 1 && str::Eq(paths[0], a));
    // Explorer's "Copy as path" for two files
    paths.Reset();
    TempStr text = str::FormatTemp("\"%s\"\r\n\"%s\"", a, b);
    utassert(ParsePastedFilePaths(text, paths) && paths.Size() == 2 && str::Eq(paths[0], a) && str::Eq(paths[1], b));
    paths.Reset();
    utassert(ParsePastedFilePaths(bSlashes, paths) && paths.Size() == 1 && str::Eq(paths[0], b));
    // file: URLs, with %20 for the space
    paths.Reset();
    TempStr bUrl = str::ReplaceTemp(bSlashes, " ", "%20");
    text = str::FormatTemp("file:///%s\nfile:///%s\n", aSlashes, bUrl);
    utassert(ParsePastedFilePaths(text, paths) && paths.Size() == 2 && str::Eq(paths[0], a) && str::Eq(paths[1], b));
    // blank lines are skipped
    paths.Reset();
    text = str::FormatTemp("\r\n\r\n  %s  \r\n\t\r\n\n", a);
    utassert(ParsePastedFilePaths(text, paths) && paths.Size() == 1 && str::Eq(paths[0], a));
    // paths are appended
    utassert(ParsePastedFilePaths(b, paths) && paths.Size() == 2 && str::Eq(paths[1], b));

    // folders, missing files, relative paths and bare names open nothing
    paths.Reset();
    utassert(!ParsePastedFilePaths(dir, paths));
    utassert(!ParsePastedFilePaths(sub, paths));
    utassert(!ParsePastedFilePaths(str::JoinTemp(sub, "\\"), paths));
    utassert(!ParsePastedFilePaths(path::JoinTemp(dir, "missing.pdf"), paths));
    utassert(!ParsePastedFilePaths("a.pdf", paths));
    utassert(!ParsePastedFilePaths(R"(sub\..\a.pdf)", paths));
    utassert(!ParsePastedFilePaths(nullptr, paths));
    utassert(!ParsePastedFilePaths("", paths));
    utassert(!ParsePastedFilePaths(" \r\n\t\r\n", paths));
    utassert(paths.Size() == 0);
    // one line that is not a file stops the whole text, wherever it is
    utassert(!ParsePastedFilePaths(str::FormatTemp("%s\r\n%s\r\nhello", a, b), paths));
    utassert(!ParsePastedFilePaths(str::FormatTemp("Opened %s\r\n%s", a, b), paths));
    utassert(!ParsePastedFilePaths(str::FormatTemp("%s\r\n%s", a, path::JoinTemp(dir, "missing.pdf")), paths));
    utassert(!ParsePastedFilePaths(str::FormatTemp("%s\r\n%s", sub, a), paths));
    utassert(paths.Size() == 0);

    // at most kMaxPastedPaths lines
    str::Str many;
    for (int i = 0; i < kMaxPastedPaths; i++) {
        many.AppendFmt("%s\r\n", (i % 2) ? a : b);
    }
    utassert(ParsePastedFilePaths(many.Get(), paths) && paths.Size() == kMaxPastedPaths);
    paths.Reset();
    many.Append("\r\n  \r\n");
    utassert(ParsePastedFilePaths(many.Get(), paths) && paths.Size() == kMaxPastedPaths);
    paths.Reset();
    many.Append(a);
    utassert(!ParsePastedFilePaths(many.Get(), paths) && paths.Size() == 0);

    file::Delete(a);
    file::Delete(b);
    RemoveDirectoryW(ToWStrTemp(sub));
    RemoveDirectoryW(ToWStrTemp(dir));
    utassert(!dir::Exists(dir));
    str::Free(dir);
    str::Free(sub);
    str::Free(a);
    str::Free(b);
}

static void TestPresentationDisplayMode() {
    // presentation shows the non-continuous form of the normal layout
    utassert(PresentationDisplayMode(DisplayMode::SinglePage) == DisplayMode::SinglePage);
    utassert(PresentationDisplayMode(DisplayMode::Continuous) == DisplayMode::SinglePage);
    utassert(PresentationDisplayMode(DisplayMode::Facing) == DisplayMode::Facing);
    utassert(PresentationDisplayMode(DisplayMode::ContinuousFacing) == DisplayMode::Facing);
    utassert(PresentationDisplayMode(DisplayMode::BookView) == DisplayMode::BookView);
    utassert(PresentationDisplayMode(DisplayMode::ContinuousBookView) == DisplayMode::BookView);
    utassert(PresentationDisplayMode(DisplayMode::Automatic) == DisplayMode::SinglePage);

    // the layouts presentation accepts: exactly the non-continuous ones
    DisplayMode modes[] = {DisplayMode::Automatic,         DisplayMode::SinglePage, DisplayMode::Facing,
                           DisplayMode::BookView,          DisplayMode::Continuous, DisplayMode::ContinuousFacing,
                           DisplayMode::ContinuousBookView};
    for (DisplayMode mode : modes) {
        DisplayMode pres = PresentationDisplayMode(mode);
        utassert(!IsContinuous(pres));
        utassert(PresentationDisplayMode(pres) == pres);
        bool accepted = PresentationDisplayMode(mode) == mode;
        utassert(accepted == (mode != DisplayMode::Automatic && !IsContinuous(mode)));
        // the number of pages side by side is kept
        if (mode != DisplayMode::Automatic) {
            utassert(IsSingle(pres) == IsSingle(mode));
            utassert(IsFacing(pres) == IsFacing(mode));
            utassert(IsBookView(pres) == IsBookView(mode));
        }
    }
}

// a document open in two views keeps the place of the view used most recently,
// whichever order the views are saved in
static void TestFileStateWriters() {
    {
        FileStateWriters w;
        utassert(w.Claim("a.pdf", 0));
        utassert(w.Claim("a.pdf", 0));
        utassert(w.Claim("a.pdf", 5));
        utassert(!w.Claim("a.pdf", 3));
        utassert(!w.Claim("A.PDF", 4));
        utassert(w.Claim("a.pdf", 5));
        utassert(w.Claim("b.pdf", 1));
        utassert(w.Claim("A.pdf", 7));
        utassert(!w.Claim("a.pdf", 5));
        utassert(!w.Claim("a.pdf", 0));
        utassert(!w.Claim("b.pdf", 0));
        utassert(w.Claim("b.pdf", 2));
    }
    // reading view stamp 9, reference view stamp 4: both save orders keep the reading view
    for (int order = 0; order < 2; order++) {
        FileStateWriters w;
        const char* place = "saved";
        u64 stamps[2] = {4, 9};
        const char* places[2] = {"reference", "reading"};
        for (int i = 0; i < 2; i++) {
            int view = order == 0 ? i : 1 - i;
            if (w.Claim("doc.pdf", stamps[view])) {
                place = places[view];
            }
        }
        utassert(str::Eq(place, "reading"));
        // the reading view is closed: its last write stands against the reference view
        utassert(!w.Claim("doc.pdf", 4));
        // the reference view is used again: it takes over
        utassert(w.Claim("doc.pdf", 10));
    }
}

static void TestSidebarWidth() {
    const int base = SidebarLayoutScale(96, 100);
    const int hd = SidebarLayoutScale(120, 100);  // 1920x1080 at 125%, automatic UI scale 100%
    const int uhd = SidebarLayoutScale(192, 125); // 3840x2160 at 200%, automatic UI scale 125%
    utassert(base == kSidebarBaseLayoutScale);

    // saved widths are pixels at 96 DPI and 100% UI scale
    utassert(SidebarDxToPixels(240, true, base) == 240);
    utassert(SidebarDxToPixels(240, true, hd) == 300);
    utassert(SidebarDxToPixels(240, true, uhd) == 600);
    utassert(SidebarDxToPixels(240, true, SidebarLayoutScale(96, 200)) == 480);
    utassert(SidebarDxFromPixels(300, hd) == 240);
    utassert(SidebarDxFromPixels(600, uhd) == 240);
    utassert(SidebarDxFromPixels(646, uhd) == 258);

    // one saved width takes the same share of a maximized window on either monitor
    // (3840 px wide on the 4K monitor, 1920 px on the HD one)
    int onHd = SidebarDxToPixels(258, true, hd);
    int onUhd = SidebarDxToPixels(258, true, uhd);
    utassert(onHd == 323 && onUhd == 645);
    utassert(std::abs(onHd * 3840 - onUhd * 1920) <= 1920);

    // nothing saved: 0 stays 0, so the default width (a quarter of the window) applies
    utassert(SidebarDxToPixels(0, true, uhd) == 0);
    utassert(SidebarDxToPixels(0, false, uhd) == 0);
    utassert(SidebarDxToPixels(-5, true, uhd) == 0);
    utassert(SidebarDxFromPixels(0, uhd) == 0);

    // a width from an older settings file is screen pixels and is used once as it is
    utassert(SidebarDxToPixels(646, false, hd) == 646);
    utassert(SidebarDxToPixels(646, false, uhd) == 646);
    // remembering it converts it with the window's scale
    utassert(SidebarDxFromPixels(646, hd) == 517);
    utassert(SidebarDxToPixels(517, true, hd) == 646);

    // restore and save at the same scale gives back the same saved width; save and
    // restore gives back the width within half a saved unit (1 px at 250%)
    const int scales[] = {base,
                          hd,
                          uhd,
                          SidebarLayoutScale(144, 100),
                          SidebarLayoutScale(96, 250),
                          SidebarLayoutScale(192, 100),
                          SidebarLayoutScale(288, 150)};
    for (int scale : scales) {
        for (int saved = 60; saved <= 2000; saved += 3) {
            utassert(SidebarDxFromPixels(SidebarDxToPixels(saved, true, scale), scale) == saved);
        }
        for (int dx = 150; dx <= 2000; dx += 7) {
            int diff = SidebarDxToPixels(SidebarDxFromPixels(dx, scale), true, scale) - dx;
            utassert(2 * std::abs(diff) * base <= scale + base);
        }
    }

    // moving to another monitor scales the panel by the change in DPI and UI scale
    utassert(SidebarDxForScaleChange(646, uhd, hd) == 323);
    utassert(SidebarDxForScaleChange(323, hd, uhd) == 646);
    utassert(SidebarDxForScaleChange(300, hd, hd) == 300);
    utassert(SidebarDxForScaleChange(400, base, SidebarLayoutScale(144, 100)) == 600);
    // a UI scale change alone (automatic UI scale on monitors with the same DPI)
    utassert(SidebarDxForScaleChange(500, SidebarLayoutScale(144, 125), SidebarLayoutScale(144, 100)) == 400);
    // the result matches a width saved on one monitor and restored on the other
    for (int dx = 150; dx <= 1500; dx += 11) {
        int moved = SidebarDxForScaleChange(dx, uhd, hd);
        int restored = SidebarDxToPixels(SidebarDxFromPixels(dx, uhd), true, hd);
        utassert(moved - restored <= 1 && restored - moved <= 1);
    }
    // no width or an unknown scale: unchanged
    utassert(SidebarDxForScaleChange(0, uhd, hd) == 0);
    utassert(SidebarDxForScaleChange(300, 0, hd) == 300);
    utassert(SidebarDxForScaleChange(300, uhd, 0) == 300);
}

static DocCopy* AddTestDocCopy(FileState* fs, int id, int pageNo, u64 lastUse) {
    DocCopy* c = (DocCopy*)DeserializeStruct(&gDocCopyInfo, nullptr);
    c->id = id;
    c->pageNo = pageNo;
    c->lastUse = lastUse;
    fs->copies->Append(c);
    return c;
}

static void TestDocCopies() {
    FileState* fs = (FileState*)DeserializeStruct(&gFileStateInfo, nullptr);
    utassert(fs->copies && fs->copies->Size() == 0);

    // without entries: one copy, id 0
    utassert(DocCopyCount(fs) == 1);
    utassert(DocCopyIdAt(fs, 0) == 0);
    utassert(HasDocCopy(fs, 0) && !HasDocCopy(fs, 1));
    utassert(NewDocCopyId(fs) == 1);
    Vec<int> none;
    Vec<int> taken0;
    taken0.Append(0);
    utassert(ChooseDocCopyLink(fs, kDocCopyAuto, none) == 0);
    utassert(ChooseDocCopyLink(fs, 0, none) == 0);
    // a copy that no longer exists: the most recently read one
    utassert(ChooseDocCopyLink(fs, 3, none) == 0);
    // a copy another view shows is not shared
    utassert(ChooseDocCopyLink(fs, kDocCopyAuto, taken0) == kDocCopyNone);
    utassert(ChooseDocCopyLink(fs, kDocCopyNone, none) == kDocCopyNone);
    utassert(DocCopyToDrop(fs, 1) == -1);
    utassert(InvalidDocCopyIdx(fs) == -1);

    // with entries, the most recently read first
    AddTestDocCopy(fs, 2, 5, 30);
    AddTestDocCopy(fs, 0, 3, 20);
    utassert(DocCopyCount(fs) == 2);
    utassert(DocCopyIdAt(fs, 0) == 2 && DocCopyIdAt(fs, 1) == 0);
    utassert(HasDocCopy(fs, 0) && HasDocCopy(fs, 2) && !HasDocCopy(fs, 1));
    utassert(FindDocCopy(fs, 2)->pageNo == 5 && !FindDocCopy(fs, 1));
    utassert(NewDocCopyId(fs) == 3);
    Vec<int> taken2;
    taken2.Append(2);
    utassert(ChooseDocCopyLink(fs, 0, none) == 0);
    utassert(ChooseDocCopyLink(fs, kDocCopyAuto, none) == 2);
    utassert(ChooseDocCopyLink(fs, 1, none) == 2);
    utassert(ChooseDocCopyLink(fs, 2, taken2) == kDocCopyNone);
    utassert(ChooseDocCopyLink(fs, kDocCopyAuto, taken2) == kDocCopyNone);
    utassert(ChooseDocCopyLink(fs, 0, taken2) == 0);

    // order by the last use of the views that recorded the copies
    AddTestDocCopy(fs, 3, 7, 40);
    OrderDocCopyByUse(fs, 3, false);
    utassert(DocCopyIdAt(fs, 0) == 3 && DocCopyIdAt(fs, 1) == 2 && DocCopyIdAt(fs, 2) == 0);
    // not recorded by a view used since startup: keeps its place
    AddTestDocCopy(fs, 4, 2, 0);
    OrderDocCopyByUse(fs, 4, false);
    utassert(DocCopyIdAt(fs, 3) == 4);
    // the view that wrote the FileState's place goes first
    OrderDocCopyByUse(fs, 0, true);
    utassert(DocCopyIdAt(fs, 0) == 0 && DocCopyIdAt(fs, 1) == 3 && DocCopyIdAt(fs, 2) == 2);
    OrderDocCopyByUse(fs, 9, true);
    utassert(DocCopyCount(fs) == 4 && InvalidDocCopyIdx(fs) == -1);

    // at the limit the least recently read copy is dropped, unless the view is older
    utassert(DocCopyToDrop(fs, 1) == 3);
    FindDocCopy(fs, 4)->lastUse = 50;
    utassert(DocCopyToDrop(fs, 45) == kNoDocCopyToDrop);
    utassert(DocCopyToDrop(fs, 60) == 3);

    // entries a settings file should not have held
    AddTestDocCopy(fs, 7, 1, 0);
    utassert(InvalidDocCopyIdx(fs) == 4);
    FreeStruct(&gDocCopyInfo, fs->copies->Pop());
    FindDocCopy(fs, 2)->id = 3;
    utassert(InvalidDocCopyIdx(fs) == 2);
    FindDocCopy(fs, 0)->id = -1;
    utassert(InvalidDocCopyIdx(fs) == 0);

    // places
    str::ReplaceWithCopy(&fs->zoom, "120");
    str::ReplaceWithCopy(&fs->displayMode, "book view");
    fs->pageNo = 12;
    fs->scrollPos = PointF(10, 20);
    fs->rotation = 90;
    fs->displayR2L = true;
    DocCopy* c = fs->copies->at(1);
    CopyPlaceToDocCopy(fs, c);
    utassert(str::Eq(c->zoom, "120") && str::Eq(c->displayMode, "book view") && c->pageNo == 12);
    utassert(c->scrollPos.x == 10 && c->scrollPos.y == 20 && c->rotation == 90 && c->displayR2L);
    str::ReplaceWithCopy(&c->zoom, "fit width");
    c->pageNo = 2;
    c->rotation = 0;
    c->displayR2L = false;
    CopyPlaceFromDocCopy(c, fs);
    utassert(str::Eq(fs->zoom, "fit width") && fs->pageNo == 2 && fs->rotation == 0 && !fs->displayR2L);
    FreeStruct(&gFileStateInfo, fs);
}

static void TestDocCopySettings() {
    // a settings entry without copies (as older versions write it)
    const char* before = "FilePath = a.pdf\nPageNo = 4\nZoom = fit page\n";
    FileState* fs = (FileState*)DeserializeStruct(&gFileStateInfo, before);
    utassert(fs->copies && fs->copies->Size() == 0 && fs->pageNo == 4);
    {
        // one copy writes no Copies
        AutoFree s((char*)SerializeStruct(&gFileStateInfo, fs).data());
        utassert(!str::Find(s, "Copies"));
    }
    DocCopy* c = AddTestDocCopy(fs, 1, 9, 77);
    str::ReplaceWithCopy(&c->zoom, "125");
    str::ReplaceWithCopy(&c->displayMode, "continuous");
    c->scrollPos = PointF(-1, 33.5f);
    c->rotation = 270;
    c->displayR2L = true;
    AddTestDocCopy(fs, 0, 4, 0);
    AutoFree s((char*)SerializeStruct(&gFileStateInfo, fs).data());
    utassert(str::Find(s, "Copies ["));
    FreeStruct(&gFileStateInfo, fs);

    fs = (FileState*)DeserializeStruct(&gFileStateInfo, s);
    utassert(fs->copies->Size() == 2 && fs->pageNo == 4);
    c = fs->copies->at(0);
    utassert(c->id == 1 && c->pageNo == 9 && str::Eq(c->zoom, "125") && str::Eq(c->displayMode, "continuous"));
    utassert(c->scrollPos.x == -1 && c->scrollPos.y == 33.5f && c->rotation == 270 && c->displayR2L);
    // the use stamp is not saved
    utassert(c->lastUse == 0);
    c = fs->copies->at(1);
    utassert(c->id == 0 && c->pageNo == 4 && !c->displayR2L);
    {
        // the same text again
        AutoFree s2((char*)SerializeStruct(&gFileStateInfo, fs).data());
        utassert(str::Eq(s, s2));
    }
    FreeStruct(&gFileStateInfo, fs);

    // a session tab's copy
    TabState* ts = (TabState*)DeserializeStruct(&gTabStateInfo, "FilePath = a.pdf\nPageNo = 2\n");
    utassert(ts->copyId == 0);
    ts->copyId = 3;
    AutoFree t((char*)SerializeStruct(&gTabStateInfo, ts).data());
    utassert(str::Find(t, "CopyId = 3"));
    FreeStruct(&gTabStateInfo, ts);
    ts = (TabState*)DeserializeStruct(&gTabStateInfo, t);
    utassert(ts->copyId == 3 && ts->pageNo == 2);
    FreeStruct(&gTabStateInfo, ts);
}

static HomeTile MakeHomeTile(int doc, int copyId, const char* name, int score, bool pinned = false, int order = 0) {
    HomeTile t;
    t.doc = doc;
    t.copyId = copyId;
    t.name = name;
    t.score = score;
    t.pinned = pinned;
    t.order = order;
    return t;
}

// the display order as "doc.copy" pairs, e.g. "4.0 3.0 1.0"
static TempStr HomeOrderTemp(const Vec<HomeTile>& tiles) {
    Vec<int> order;
    OrderHomeTiles(tiles, false, order);
    str::Str s;
    for (int i : order) {
        if (s.size() > 0) {
            s.Append(" ");
        }
        s.AppendFmt("%d.%d", tiles[i].doc, tiles[i].copyId);
    }
    return str::DupTemp(s.Get());
}

// drops the tile `dragged` at `slot` of the other tiles' display order
static void DropHomeTile(Vec<HomeTile>& tiles, int dragged, int slot) {
    Vec<int> order;
    OrderHomeTiles(tiles, false, order);
    Vec<int> others;
    for (int i : order) {
        if (i != dragged) {
            others.Append(i);
        }
    }
    ApplyHomeDrop(tiles, others, dragged, slot);
}

static void TestHomeOrder() {
    Vec<HomeTile> tiles;
    tiles.Append(MakeHomeTile(0, 0, "e.pdf", 0));
    tiles.Append(MakeHomeTile(1, 0, "d.pdf", 5));
    tiles.Append(MakeHomeTile(2, 0, "c.pdf", 3));
    tiles.Append(MakeHomeTile(3, 0, "b.pdf", 0, true));
    tiles.Append(MakeHomeTile(4, 0, "a.pdf", 9, true));
    tiles.Append(MakeHomeTile(5, 2, "f.pdf", 4));
    tiles.Append(MakeHomeTile(5, 0, "f.pdf", 4));
    tiles.Append(MakeHomeTile(6, 0, "g.pdf", 2));
    // pinned by name; frequent (score 3 or more) by score; the rest newest first;
    // a document's copies together, by id
    utassert(HomeOrderIsAutomatic(tiles));
    utassert(str::Eq(HomeOrderTemp(tiles), "4.0 3.0 1.0 5.0 5.2 2.0 0.0 6.0"));
    {
        Vec<int> order;
        OrderHomeTiles(tiles, true, order);
        // HomePageSortByFrequentlyRead: every unpinned document by score
        utassert(tiles[order[2]].doc == 1 && tiles[order[5]].doc == 2 && tiles[order[6]].doc == 6 &&
                 tiles[order[7]].doc == 0);
    }

    // at most kHomeFrequentMaxDocs documents are frequent
    Vec<HomeTile> many;
    for (int i = 0; i < 7; i++) {
        many.Append(MakeHomeTile(i, 0, "x.pdf", 3 + i));
    }
    many.Append(MakeHomeTile(7, 0, "y.pdf", 0));
    utassert(str::Eq(HomeOrderTemp(many), "6.0 5.0 4.0 3.0 2.0 0.0 1.0 7.0"));

    // dropping next to a pinned tile pins it: before the first, between, after the last
    Vec<HomeTile> t = tiles;
    DropHomeTile(t, 0, 0);
    utassert(t[0].pinned && t[0].order == 1 && t[4].order == 2 && t[3].order == 3);
    utassert(str::Eq(HomeOrderTemp(t), "0.0 4.0 3.0 1.0 5.0 5.2 2.0 6.0"));
    // the unpinned tiles keep the automatic order
    utassert(t[1].order == 0 && t[7].order == 0);
    t = tiles;
    DropHomeTile(t, 0, 2);
    utassert(t[0].pinned && str::Eq(HomeOrderTemp(t), "4.0 3.0 0.0 1.0 5.0 5.2 2.0 6.0"));
    t = tiles;
    DropHomeTile(t, 0, 1);
    utassert(t[0].pinned && str::Eq(HomeOrderTemp(t), "4.0 0.0 3.0 1.0 5.0 5.2 2.0 6.0"));
    // further into the unpinned tiles: unpinned, and the unpinned order is kept from now on
    DropHomeTile(t, 0, 4);
    utassert(!t[0].pinned);
    utassert(str::Eq(HomeOrderTemp(t), "4.0 3.0 1.0 5.0 0.0 5.2 2.0 6.0"));
    utassert(t[1].order == 1 && t[6].order == 2 && t[0].order == 3 && t[5].order == 4 && t[7].order == 6);
    utassert(!HomeOrderIsAutomatic(t));
    // a pinned tile dropped among the unpinned ones is unpinned
    DropHomeTile(t, 3, 5);
    utassert(!t[3].pinned && str::Eq(HomeOrderTemp(t), "4.0 1.0 5.0 0.0 5.2 3.0 2.0 6.0"));
    // the only pinned tile stays pinned at the front, and is unpinned further on
    Vec<HomeTile> one = t;
    DropHomeTile(one, 4, 0);
    utassert(one[4].pinned);
    DropHomeTile(one, 4, 1);
    utassert(!one[4].pinned && str::Eq(HomeOrderTemp(one), "1.0 4.0 5.0 0.0 5.2 3.0 2.0 6.0"));
    // with no pinned tile, a drop at the front does not pin
    DropHomeTile(one, 6, 0);
    utassert(!one[6].pinned && str::Eq(HomeOrderTemp(one), "5.0 1.0 4.0 0.0 5.2 3.0 2.0 6.0"));

    // a newly opened document (no order) goes to the front of the unpinned tiles;
    // a reopened one keeps its place
    Vec<HomeTile> later;
    for (HomeTile x : t) {
        x.doc++;
        later.Append(x);
    }
    later.Append(MakeHomeTile(0, 0, "new.pdf", 1));
    utassert(str::Eq(HomeOrderTemp(later), "5.0 0.0 2.0 6.0 1.0 6.2 4.0 3.0 7.0"));

    // a copy without an order goes right after its document's tile with one
    Vec<HomeTile> copies = t;
    copies.Append(MakeHomeTile(2, 3, "c.pdf", 3));
    utassert(str::Eq(HomeOrderTemp(copies), "4.0 1.0 5.0 0.0 5.2 3.0 2.0 2.3 6.0"));

    // Sort automatically
    for (HomeTile& x : t) {
        x.order = 0;
    }
    utassert(HomeOrderIsAutomatic(t));
    utassert(str::Eq(HomeOrderTemp(t), "4.0 1.0 5.0 5.2 2.0 0.0 3.0 6.0"));

    // the drop rule itself
    utassert(HomeDropPins(2, false, 0) && HomeDropPins(2, false, 2) && !HomeDropPins(2, false, 3));
    utassert(HomeDropPins(2, true, 2) && !HomeDropPins(2, true, 3));
    utassert(HomeDropPins(0, true, 0) && !HomeDropPins(0, true, 1) && !HomeDropPins(0, false, 0));
}

static void TestHomeGrid() {
    // at 100%: 212 x 150 tiles, 38 and 58 pixel gaps, margins 40 (sides, bottom) and 50 (top)
    HomeGridMetrics m = HomeGridMetricsAt100(1400, 900);
    utassert(HomeColsThatFit(m) == 5 && HomeRowsThatFit(m) == 4);
    HomeGrid g = LayoutHomeGrid(m, 12);
    utassert(g.cols == 5 && g.rows == 3 && g.shown == 12);
    g = LayoutHomeGrid(m, 3);
    utassert(g.cols == 5 && g.rows == 1 && g.shown == 3);
    // no room to widen: the last ones are hidden
    g = LayoutHomeGrid(m, 25);
    utassert(g.cols == 5 && g.rows == 4 && g.shown == 20);

    m = HomeGridMetricsAt100(2000, 900);
    utassert(HomeColsThatFit(m) == 7);
    g = LayoutHomeGrid(m, 12);
    // up to 5 columns, centred
    utassert(g.cols == 5 && g.rows == 3 && g.x == 40 + (2000 - 1212 - 80) / 2);
    // the rows reach the bottom: just as many columns as needed
    g = LayoutHomeGrid(m, 22);
    utassert(g.cols == 6 && g.rows == 4 && g.shown == 22);
    g = LayoutHomeGrid(m, 40);
    utassert(g.cols == 7 && g.rows == 4 && g.shown == 28);
    g = LayoutHomeGrid(m, 0);
    utassert(g.rows == 0 && g.shown == 0);

    // too short for a row
    m = HomeGridMetricsAt100(1400, 200);
    g = LayoutHomeGrid(m, 5);
    utassert(g.rows == 0 && g.shown == 0);
    // narrower than one tile: one column
    m = HomeGridMetricsAt100(200, 900);
    utassert(HomeColsThatFit(m) == 1);

    // the history cap: 1.5 times what fits on 7680 x 4320 at 100% (30 x 20)
    m = HomeGridMetricsAt100(7680, 4320);
    utassert(HomeColsThatFit(m) == 30 && HomeRowsThatFit(m) == 20);
    utassert(HomeHistoryCap() == 900);

    // at 200% everything doubles: the same grid in twice the pixels
    HomeGridMetrics m2 = HomeGridMetricsAt100(2800, 1800);
    m2.gridTop *= 2;
    m2.marginLeft *= 2;
    m2.marginRight *= 2;
    m2.marginBottom *= 2;
    m2.tileDx *= 2;
    m2.tileDy *= 2;
    m2.spaceX *= 2;
    m2.spaceY *= 2;
    g = LayoutHomeGrid(m2, 25);
    utassert(g.cols == 5 && g.rows == 4 && g.shown == 20);
}

static void TestHomeShadowPieces() {
    // resting and lifted shadows at UI scales from 75% to 250% of 96 dpi
    for (int pct = 75; pct <= 250; pct += 5) {
        for (int lifted = 0; lifted < 2; lifted++) {
            int off = (lifted ? 6 : 3) * pct / 100;
            int blur = std::max(2, (lifted ? 9 : 6) * pct / 100);
            int corner = 10 * pct / 100;
            HomeShadowSprite s = HomeShadowSpriteGeometry(off, blur, corner);
            // the layers, from off - blur to off + blur beyond the page, lie inside the sprite
            utassert(s.origin + off - blur >= 1 && s.origin + s.page + off + blur <= s.size - 1);
            // the middle starts after the layers' corners on the left and ends before them on the right
            int mid = s.size - 2 * s.edge;
            utassert(mid >= 1);
            utassert(s.edge - s.origin >= off + (corner + 1) / 2);
            utassert(s.size - s.edge - s.origin <= off + s.page - (corner + 1) / 2);
            // a tile at 200% and a thin one: the pieces cover the shadow's bounds once
            Rect tiles[2] = {Rect(37, 53, 424, 300), Rect(-5, 7, s.page - mid, s.page)};
            for (const Rect& tile : tiles) {
                Rect target = HomeShadowBounds(s, tile);
                utassert(target.x == tile.x + off - blur - 1 && target.Right() == tile.Right() + off + blur + 1);
                Rect src[9], dst[9];
                utassert(HomeShadowSlices(s, target, src, dst));
                i64 area = 0;
                for (int i = 0; i < 9; i++) {
                    utassert(dst[i].dx >= 0 && dst[i].dy >= 0);
                    utassert(target.Intersect(dst[i]) == dst[i] || dst[i].IsEmpty());
                    utassert(src[i].x >= 0 && src[i].y >= 0 && src[i].Right() <= s.size && src[i].Bottom() <= s.size);
                    area += (i64)dst[i].dx * dst[i].dy;
                    for (int j = 0; j < i; j++) {
                        utassert(dst[i].Intersect(dst[j]).IsEmpty());
                    }
                }
                utassert(area == (i64)target.dx * target.dy);
                // corners as they are
                for (int i : {0, 2, 6, 8}) {
                    utassert(src[i].dx == dst[i].dx && src[i].dy == dst[i].dy && src[i].dx == s.edge);
                }
            }
            // too small for the corners
            Rect src[9], dst[9];
            utassert(!HomeShadowSlices(s, HomeShadowBounds(s, Rect(0, 0, s.page - mid - 1, 300)), src, dst));
        }
    }
}

static void TestTilePinSettings() {
    // a document without copies keeps its pin and order in FileStates
    FileState* fs = (FileState*)DeserializeStruct(&gFileStateInfo, "FilePath = a.pdf\nIsPinned = true\n");
    utassert(fs->isPinned && fs->tileOrder == 0);
    utassert(IsDocCopyPinned(fs, 0) && DocCopyTileOrder(fs, 0) == 0);
    {
        // no TileOrder line while it is 0
        AutoFree s((char*)SerializeStruct(&gFileStateInfo, fs).data());
        utassert(!str::Find(s, "TileOrder"));
    }
    SetDocCopyTileOrder(fs, 0, 3);
    SetDocCopyPinned(fs, 0, false);
    utassert(!fs->isPinned && fs->tileOrder == 3);
    {
        AutoFree s((char*)SerializeStruct(&gFileStateInfo, fs).data());
        utassert(str::Find(s, "TileOrder = 3"));
        FileState* back = (FileState*)DeserializeStruct(&gFileStateInfo, s);
        utassert(back->tileOrder == 3 && !back->isPinned);
        FreeStruct(&gFileStateInfo, back);
    }

    // with copies, each tile has its own; the document is pinned while any tile is
    AddTestDocCopy(fs, 0, 1, 0);
    AddTestDocCopy(fs, 2, 5, 0);
    utassert(!IsDocCopyPinned(fs, 0) && !IsDocCopyPinned(fs, 2));
    SetDocCopyPinned(fs, 2, true);
    SetDocCopyTileOrder(fs, 2, 1);
    utassert(fs->isPinned && IsDocCopyPinned(fs, 2) && !IsDocCopyPinned(fs, 0) && DocCopyTileOrder(fs, 2) == 1);
    AutoFree s((char*)SerializeStruct(&gFileStateInfo, fs).data());
    // the copy's own lines, and none for the copy without a pin or an order
    utassert(str::Find(s, "IsPinned = true") && str::Find(s, "TileOrder = 1"));
    FreeStruct(&gFileStateInfo, fs);
    fs = (FileState*)DeserializeStruct(&gFileStateInfo, s);
    utassert(fs->isPinned && IsDocCopyPinned(fs, 2) && !IsDocCopyPinned(fs, 0) && DocCopyTileOrder(fs, 2) == 1);
    ReconcileDocCopyPins(fs);
    utassert(IsDocCopyPinned(fs, 2) && !IsDocCopyPinned(fs, 0));
    SetDocCopyPinned(fs, 2, false);
    utassert(!fs->isPinned);

    // an older version kept the document's pin but dropped those of its copies
    fs->isPinned = true;
    ReconcileDocCopyPins(fs);
    utassert(IsDocCopyPinned(fs, 0) && IsDocCopyPinned(fs, 2));
    // ... or unpinned the document
    fs->isPinned = false;
    ReconcileDocCopyPins(fs);
    utassert(!IsDocCopyPinned(fs, 0) && !IsDocCopyPinned(fs, 2));
    FreeStruct(&gFileStateInfo, fs);
}

static void TestJumpListTasks() {
    // menu labels without their access keys
    utassert(str::Eq(StripAccessKeyTemp("New &window"), "New window"));
    utassert(str::Eq(StripAccessKeyTemp("Novi p&rozor"), "Novi prozor"));
    utassert(str::Eq(StripAccessKeyTemp("&Open..."), "Open..."));
    // "(&W)" suffix (Chinese, Japanese, Korean), with or without a space before it
    utassert(str::Eq(StripAccessKeyTemp("\xe6\x96\xb0\xe5\xbb\xba\xe7\xaa\x97\xe5\x8f\xa3(&W)"),
                     "\xe6\x96\xb0\xe5\xbb\xba\xe7\xaa\x97\xe5\x8f\xa3"));
    utassert(str::Eq(StripAccessKeyTemp("Open (&O)..."), "Open..."));
    utassert(str::Eq(StripAccessKeyTemp("Save && close"), "Save & close"));
    utassert(str::Eq(StripAccessKeyTemp("A (&&) B"), "A (&) B"));
    utassert(str::Eq(StripAccessKeyTemp("Plain"), "Plain"));
    utassert(str::Eq(StripAccessKeyTemp("ends with &"), "ends with "));
    utassert(str::Eq(StripAccessKeyTemp(""), ""));
    utassert(str::Eq(StripAccessKeyTemp(nullptr), ""));

    // each task's arguments parse to the intended switches and name no file
    for (int i = 0; i < kJumpListTaskCount; i++) {
        auto task = (JumpListTask)i;
        TempStr cmdLine = str::JoinTemp(R"("C:\Program Files\SiporaPDF\SiporaPDF.exe" )", JumpListTaskArgs(task));
        Flags f;
        ParseFlags(ToWStrTemp(cmdLine), f);
        utassert(f.fileNames.Size() == 0);
        utassert(!f.inNewWindow);
        utassert(f.openDialog == (task == JumpListTask::OpenFile));
    }
    utassert(str::Eq(JumpListTaskArgs(JumpListTask::NewWindow), ""));
    utassert(str::Eq(JumpListTaskArgs(JumpListTask::OpenFile), "-open-dialog"));

    // the switch keeps files given with it (they are opened and the dialog is not shown)
    Flags f;
    ParseFlags(L"SiporaPDF.exe -open-dialog foo.pdf", f);
    utassert(f.openDialog && f.fileNames.Size() == 1 && str::Eq(f.fileNames.At(0), "foo.pdf"));
    Flags g;
    ParseFlags(L"SiporaPDF.exe foo.pdf", g);
    utassert(!g.openDialog);
}

static bool SameStr(const char* a, const char* b) {
    return (!a && !b) || (a && b && str::Eq(a, b));
}

// The flags a viewer reads from its command line, apart from the hidden restart switch.
static bool SameFlags(const Flags& a, const Flags& b) {
    if (a.fileNames.Size() != b.fileNames.Size()) {
        return false;
    }
    for (int i = 0; i < a.fileNames.Size(); i++) {
        if (!str::Eq(a.fileNames[i], b.fileNames[i])) {
            return false;
        }
    }
    if (a.globalPrefArgs.Size() != b.globalPrefArgs.Size()) {
        return false;
    }
    for (int i = 0; i < a.globalPrefArgs.Size(); i++) {
        if (!SameStr(a.globalPrefArgs[i], b.globalPrefArgs[i])) {
            return false;
        }
    }
    return a.exitWhenDone == b.exitWhenDone && a.printDialog == b.printDialog &&
           SameStr(a.printerName, b.printerName) && SameStr(a.printSettings, b.printSettings) &&
           SameStr(a.forwardSearchOrigin, b.forwardSearchOrigin) && a.forwardSearchLine == b.forwardSearchLine &&
           a.reuseDdeInstance == b.reuseDdeInstance && SameStr(a.destName, b.destName) &&
           a.pageNumber == b.pageNumber && a.restrictedUse == b.restrictedUse &&
           a.enterPresentation == b.enterPresentation && a.enterFullScreen == b.enterFullScreen &&
           a.startView == b.startView && a.startZoom == b.startZoom && a.startScroll.x == b.startScroll.x &&
           a.startScroll.y == b.startScroll.y && SameStr(a.appdataDir, b.appdataDir) &&
           SameStr(a.inverseSearchCmdLine, b.inverseSearchCmdLine) && a.invertColors == b.invertColors &&
           a.inNewWindow == b.inNewWindow && SameStr(a.search, b.search) && SameStr(a.lang, b.lang) && a.log == b.log &&
           a.silent == b.silent;
}

// cmdLine's arguments survive the restart unchanged, after the hidden switch
static bool SameArgsAfterRestart(const WCHAR* cmdLine) {
    TempWStr params = PackageRestartParamsTemp(cmdLine, 4321);
    if (!params) {
        return false;
    }
    TempWStr restarted = str::JoinTemp(L"\"C:\\Program Files\\SiporaPDF\\SiporaPDF.exe\" ", params);
    StrVec before;
    StrVec after;
    ParseCmdLine(cmdLine, before);
    ParseCmdLine(restarted, after);
    if (after.Size() != before.Size() + 2) {
        return false;
    }
    if (!str::Eq(after[1], "-package-restarted") || !str::Eq(after[2], "4321")) {
        return false;
    }
    for (int i = 1; i < before.Size(); i++) {
        if (!str::Eq(before[i], after[i + 2])) {
            return false;
        }
    }
    Flags f1;
    Flags f2;
    ParseFlags(cmdLine, f1);
    ParseFlags(restarted, f2);
    return !f1.packageRestarted && f2.packageRestarted && f2.packageRestartPid == 4321 && SameFlags(f1, f2);
}

static const char* const kTestRedirectedDirs[] = {
    "C:\\Users\\me\\AppData\\Local",
    "C:\\Users\\me\\AppData\\LocalLow",
    "C:\\Users\\me\\AppData\\Roaming\\",
};

// the reason a viewer started with cmdLine stays in the package (nullptr: it restarts)
static const char* BlockerFor(const WCHAR* cmdLine, const char* appDataDir = nullptr) {
    Flags flags;
    ParseFlags(cmdLine, flags);
    return PackageRestartBlocker(flags, appDataDir, kTestRedirectedDirs, (int)dimof(kTestRedirectedDirs));
}

static bool TestFileExists(const char* path) {
    return str::EqI(path, "C:\\a.pdf") || str::EqI(path, "C:\\b c\\d\xC3\xA9.pdf");
}

static bool NamedFilesExist(const char* name1, const char* name2 = nullptr) {
    StrVec names;
    if (name1) {
        names.Append(name1);
    }
    if (name2) {
        names.Append(name2);
    }
    return AllNamedFilesExist(names, TestFileExists);
}

static void TestPackageRestart() {
    // the program name, as CommandLineToArgvW() splits it
    utassert(str::Eq(SkipProgramName(L"\"C:\\a b\\x.exe\"  a.pdf"), L"a.pdf"));
    utassert(str::Eq(SkipProgramName(L"x.exe\t\tb.pdf c"), L"b.pdf c"));
    utassert(str::Eq(SkipProgramName(L"\"C:\\a b\\x.exe\"b.pdf"), L"b.pdf"));
    utassert(str::Eq(SkipProgramName(L"x.exe"), L""));
    utassert(str::Eq(SkipProgramName(L"\"x.exe"), L""));
    utassert(!SkipProgramName(nullptr));
    utassert(!SkipProgramName(L""));
    utassert(!SkipProgramName(L" x.exe a.pdf"));
    utassert(!SkipProgramName(L"\"\" a.pdf"));
    utassert(str::Eq(PackageRestartParamsTemp(L"x.exe \"a b.pdf\"", 12), L"-package-restarted 12 \"a b.pdf\""));
    utassert(!PackageRestartParamsTemp(L" x.exe a.pdf", 12));

    // arguments reach the restarted viewer exactly: spaces, Unicode, quotes, backslashes, tabs, switches
    utassert(SameArgsAfterRestart(L"\"C:\\Program Files\\SiporaPDF\\SiporaPDF.exe\" \"C:\\My Docs\\a b.pdf\""));
    utassert(
        SameArgsAfterRestart(L"SiporaPDF.exe C:\\x.pdf -page 3 -zoom \"fit width\" "
                             L"\"D:\\B\u00FCcher\\\u65E5\u672C\u8A9E file.epub\" C:\\\U0001F600.pdf"));
    utassert(
        SameArgsAfterRestart(L"\"x.exe\" \"C:\\dir with space\\\\\" \"a\\\"b.pdf\" -search \"say \\\"hi\\\"\" "
                             L"C:\\trailing\\\\ \"\" \"c\"\"d.pdf\""));
    utassert(SameArgsAfterRestart(L"x.exe\t\"a b.pdf\"\t\tc.pdf"));
    utassert(SameArgsAfterRestart(L"\"C:\\a b\\x.exe\"first.pdf second.pdf"));
    utassert(SameArgsAfterRestart(L"x.exe"));
    utassert(SameArgsAfterRestart(L"x.exe \"\" a.pdf \"\""));
    utassert(SameArgsAfterRestart(L"x.exe %USERPROFILE%\\a.pdf C:\\100%.pdf ^&|<>.pdf"));
    utassert(SameArgsAfterRestart(
        L"x.exe -appdata \"C:\\Users\\me\\AppData\\Local\\Sipora Test\" -new-window -reuse-instance "
        L"-named-dest \"Chapter 1\" -view \"continuous facing\" -scroll 10,20 "
        L"-forward-search \"C:\\tex\\a b.tex\" 12 \"C:\\tex\\a b.pdf\" "
        L"-inverse-search \"\\\"C:\\editor.exe\\\" -g \\\"%f:%l\\\"\" -bg-color #ffffff "
        L"-set-color-range #dddddd #333333 -lang de -invert-colors -presentation -fullscreen -restrict -log "
        L"-search needle C:\\a.pdf?page=4 a.pdf#page=2"));
    {
        str::WStr many;
        many.Append(L"\"C:\\Program Files\\SiporaPDF\\SiporaPDF.exe\"");
        for (int i = 0; i < 300; i++) {
            many.Append(i % 2 ? L" \"C:\\docs\\file " : L" C:\\docs\\\u00E9t\u00E9_");
            WCHAR num[16];
            _snwprintf_s(num, dimof(num), _TRUNCATE, L"%d", i);
            many.Append(num);
            many.Append(i % 2 ? L".pdf\"" : L".pdf");
        }
        utassert(SameArgsAfterRestart(many.Get()));
    }

    // which command lines restart and which carry on in place
    utassert(!BlockerFor(L"x.exe"));
    utassert(!BlockerFor(L"x.exe a.pdf \"b c.pdf\""));
    utassert(
        !BlockerFor(L"x.exe -new-window -reuse-instance -page 3 -search x -log -silent -restrict -lang de "
                    L"-forward-search a.tex 3 a.pdf -presentation a.pdf"));
    utassert(str::Eq(BlockerFor(L"x.exe -package-restarted 12 a.pdf"), "restarted once already"));
    utassert(str::Eq(BlockerFor(L"x.exe -print-to-default a.pdf"), "printing"));
    utassert(str::Eq(BlockerFor(L"x.exe -print-to \"My Printer\" a.pdf"), "printing"));
    utassert(str::Eq(BlockerFor(L"x.exe -print-dialog a.pdf"), "printing"));
    utassert(str::Eq(BlockerFor(L"x.exe -print-dialog -exit-when-done a.pdf"), "printing"));
    utassert(str::Eq(BlockerFor(L"x.exe -exit-when-done a.pdf"), "-exit-when-done"));
    utassert(str::Eq(BlockerFor(L"x.exe -exit-on-print a.pdf"), "-exit-when-done"));
    utassert(str::Eq(BlockerFor(L"x.exe -dde \"[Open(\\\"C:\\a.pdf\\\")]\""), "-dde"));
    utassert(str::Eq(BlockerFor(L"x.exe -plugin 1234 a.pdf"), "plugin mode"));
    utassert(str::Eq(BlockerFor(L"x.exe -plugin http://example.com/a.pdf 1234 a.pdf"), "plugin mode"));
    utassert(str::Eq(BlockerFor(L"x.exe -stress-test C:\\docs 2x"), "stress test"));
    utassert(str::Eq(BlockerFor(L"x.exe -bench a.pdf"), "developer mode"));
    utassert(str::Eq(BlockerFor(L"x.exe -render 1 a.pdf"), "developer mode"));
    utassert(str::Eq(BlockerFor(L"x.exe -extract-text 1 a.pdf"), "developer mode"));
    utassert(str::Eq(BlockerFor(L"x.exe -console a.pdf"), "developer mode"));
    utassert(str::Eq(BlockerFor(L"x.exe -tester"), "developer mode"));
    utassert(str::Eq(BlockerFor(L"x.exe -regress"), "developer mode"));
    utassert(str::Eq(BlockerFor(L"x.exe -testapp"), "developer mode"));
    utassert(str::Eq(BlockerFor(L"x.exe -preview-pipe pipe"), "developer mode"));
    utassert(str::Eq(BlockerFor(L"x.exe -ifilter-pipe pipe"), "developer mode"));
    utassert(str::Eq(BlockerFor(L"x.exe -test-preview-pipe a.pdf"), "developer mode"));
    utassert(str::Eq(BlockerFor(L"x.exe -install"), "installer"));
    utassert(str::Eq(BlockerFor(L"x.exe -uninstall"), "installer"));
    utassert(str::Eq(BlockerFor(L"x.exe -fast-install"), "installer"));
    utassert(str::Eq(BlockerFor(L"x.exe -run-install-now"), "installer"));
    utassert(str::Eq(BlockerFor(L"x.exe -x"), "installer"));
    // -appdata: only inside the redirected folders (the caller passes the absolute directory)
    utassert(str::Eq(BlockerFor(L"x.exe -appdata D:\\Profile a.pdf", "D:\\Profile"), "-appdata outside AppData"));
    utassert(str::Eq(BlockerFor(L"x.exe a.pdf", "C:\\Users\\me\\AppData\\LocalData"), "-appdata outside AppData"));
    utassert(str::Eq(BlockerFor(L"x.exe a.pdf", "C:\\Users\\me"), "-appdata outside AppData"));
    utassert(!BlockerFor(L"x.exe a.pdf", "C:\\Users\\me\\AppData\\Local\\SiporaPDF Test"));
    utassert(!BlockerFor(L"x.exe a.pdf", "c:\\users\\ME\\appdata\\local"));
    utassert(!BlockerFor(L"x.exe a.pdf", "C:\\Users\\me\\AppData\\LocalLow\\p"));
    utassert(!BlockerFor(L"x.exe a.pdf", "C:\\Users\\me\\AppData\\Roaming\\p\\"));

    utassert(IsPathInDir("C:\\a\\b", "C:\\a"));
    utassert(IsPathInDir("C:\\a", "C:\\a\\"));
    utassert(IsPathInDir("c:\\A\\x", "C:\\a"));
    utassert(IsPathInDir("C:\\x", "C:\\"));
    utassert(!IsPathInDir("C:\\ab", "C:\\a"));
    utassert(!IsPathInDir("C:\\a", "C:\\a\\b"));
    utassert(!IsPathInDir(nullptr, "C:\\a"));
    utassert(!IsPathInDir("C:\\a", nullptr));

    // a restarted viewer declines a command line naming a file it cannot see
    utassert(NamedFilesExist(nullptr));
    utassert(NamedFilesExist("C:\\a.pdf"));
    utassert(NamedFilesExist("C:\\a.pdf", "C:\\b c\\d\xC3\xA9.pdf"));
    utassert(NamedFilesExist("C:\\a.pdf?page=3"));
    utassert(!NamedFilesExist("C:\\a.pdf", "C:\\missing.pdf"));
    utassert(!NamedFilesExist("C:\\missing.pdf?page=3"));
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
    TestKf8Index();
    TestExtendedCacheSwitch();
    TestPastedPaths();
    TestPresentationDisplayMode();
    TestSidebarWidth();
    TestFileStateWriters();
    TestDocCopies();
    TestDocCopySettings();
    TestHomeOrder();
    TestHomeGrid();
    TestHomeShadowPieces();
    TestTilePinSettings();
    TestJumpListTasks();
    TestPackageRestart();

    int res = utassert_print_results();
    DestroyTempAllocator();
    return res;
}
