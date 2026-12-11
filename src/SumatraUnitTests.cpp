/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#include "utils/BaseUtil.h"

#include "AppTools.h"

#include "utils/FileUtil.h"
#include "utils/WinUtil.h"
#include "utils/StrFormat.h"
#include "utils/ScopedWin.h"

#include "wingui/UIModels.h"

#include "Settings.h"
#include "DocController.h"
#include "EngineBase.h"
#include "GlobalPrefs.h"
#include "Flags.h"
#include "Commands.h"
#include "SiporaEditorArgs.h"
#include "UltraRetention.h"
#include "UltraOverview.h"

#include <float.h>
#include <math.h>

// must be last to over-write assert()
#include "utils/UtAssert.h"

#define utassert_fequal(a, b) utassert(fabs(a - b) < FLT_EPSILON);

static void ParseCommandLineTest() {
    {
        Flags i;
        ParseFlags(L"SumatraPDF.exe -bench foo.pdf", i);
        utassert(2 == i.pathsToBenchmark.Size());
        utassert(str::Eq("foo.pdf", i.pathsToBenchmark.At(0)));
        utassert(nullptr == i.pathsToBenchmark.At(1));
    }

    {
        Flags i;
        ParseFlags(L"SumatraPDF.exe -bench foo.pdf -fwdsearch-width 5", i);
        utassert(i.globalPrefArgs.Size() == 2);
        const char* s = i.globalPrefArgs.At(0);
        utassert(str::Eq(s, "-fwdsearch-width"));
        s = i.globalPrefArgs.At(1);
        utassert(str::Eq(s, "5"));
        utassert(2 == i.pathsToBenchmark.Size());
        utassert(str::Eq("foo.pdf", i.pathsToBenchmark.At(0)));
        utassert(nullptr == i.pathsToBenchmark.At(1));
    }

    {
        Flags i;
        ParseFlags(L"SumatraPDF.exe -bench bar.pdf loadonly", i);
        utassert(2 == i.pathsToBenchmark.Size());
        utassert(str::Eq("bar.pdf", i.pathsToBenchmark.At(0)));
        utassert(str::Eq("loadonly", i.pathsToBenchmark.At(1)));
    }

    {
        Flags i;
        ParseFlags(L"SumatraPDF.exe -bench bar.pdf 1 -set-color-range 0x123456 #abCDef", i);
        utassert(i.globalPrefArgs.Size() == 3);
        utassert(2 == i.pathsToBenchmark.Size());
        utassert(str::Eq("bar.pdf", i.pathsToBenchmark.At(0)));
        utassert(str::Eq("1", i.pathsToBenchmark.At(1)));
    }

    {
        Flags i;
        ParseFlags(L"SumatraPDF.exe -bench bar.pdf 1-5,3   -bench some.pdf 1,3,8-34", i);
        utassert(4 == i.pathsToBenchmark.Size());
        utassert(str::Eq("bar.pdf", i.pathsToBenchmark.At(0)));
        utassert(str::Eq("1-5,3", i.pathsToBenchmark.At(1)));
        utassert(str::Eq("some.pdf", i.pathsToBenchmark.At(2)));
        utassert(str::Eq("1,3,8-34", i.pathsToBenchmark.At(3)));
    }

    {
        Flags i;
        ParseFlags(L"SumatraPDF.exe -presentation -bgcolor 0xaa0c13 foo.pdf -invert-colors bar.pdf", i);
        utassert(true == i.enterPresentation);
        utassert(true == i.invertColors);
        utassert(2 == i.fileNames.Size());
        utassert(0 == i.fileNames.Find("foo.pdf"));
        utassert(1 == i.fileNames.Find("bar.pdf"));
    }

    {
        Flags i;
        ParseFlags(L"SumatraPDF.exe -bg-color 0xaa0c13 -invertcolors rosanna.pdf", i);
        utassert(true == i.invertColors);
        utassert(1 == i.fileNames.Size());
        utassert(0 == i.fileNames.Find("rosanna.pdf"));
    }

    {
        Flags i;
        ParseFlags(LR"(SumatraPDF.exe "foo \" bar \\.pdf" un\"quoted.pdf)", i);
        utassert(2 == i.fileNames.Size());
        utassert(0 == i.fileNames.Find(R"(foo " bar \\.pdf)"));
        utassert(1 == i.fileNames.Find(R"(un"quoted.pdf)"));
    }

    {
        Flags i;
        ParseFlags(
            L"SumatraPDF.exe -page 37 -view continuousfacing -zoom fitcontent -scroll 45,1234         -reuse-instance",
            i);
        utassert(0 == i.fileNames.Size());
        utassert(i.pageNumber == 37);
        utassert(i.startView == DisplayMode::ContinuousFacing);
        utassert(i.startZoom == kZoomFitContent);
        utassert(i.startScroll.x == 45 && i.startScroll.y == 1234);
    }

    {
        Flags i;
        ParseFlags(LR"(SumatraPDF.exe -view "single page" -zoom 237.45 -scroll -21,-1)", i);
        utassert(0 == i.fileNames.Size());
        utassert(i.startView == DisplayMode::SinglePage);
        utassert(i.startZoom == 237.45f);
        utassert(i.startScroll.x == -21 && i.startScroll.y == -1);
    }

    {
        Flags i;
        ParseFlags(L"SumatraPDF.exe -zoom 35%", i);
        utassert(0 == i.fileNames.Size());
        utassert(i.startZoom == 35.f);
    }

    {
        Flags i;
        ParseFlags(L"SumatraPDF.exe -zoom fit-content", i);
        utassert(i.startZoom == kZoomFitContent);
        utassert(0 == i.fileNames.Size());
    }
}

static void BenchRangeTest() {
    utassert(IsBenchPagesInfo("1"));
    utassert(IsBenchPagesInfo("2-4"));
    utassert(IsBenchPagesInfo("5,7"));
    utassert(IsBenchPagesInfo("6,8,"));
    utassert(IsBenchPagesInfo("1-3,4,6-9,13"));
    utassert(IsBenchPagesInfo("2-"));
    utassert(IsBenchPagesInfo("loadonly"));

    utassert(!IsBenchPagesInfo(""));
    utassert(!IsBenchPagesInfo("-2"));
    utassert(!IsBenchPagesInfo("2--4"));
    utassert(!IsBenchPagesInfo("4-2"));
    utassert(!IsBenchPagesInfo("1-3,loadonly"));
    utassert(!IsBenchPagesInfo(nullptr));
}

// TODO: disabled because they bring too many dependencies
static void versioncheck_test() {
    utassert(IsValidProgramVersion("1"));
    utassert(IsValidProgramVersion("1.1"));
    utassert(IsValidProgramVersion("1.1.1\r\n"));
    utassert(IsValidProgramVersion("2662"));

    utassert(!IsValidProgramVersion("1.1b"));
    utassert(!IsValidProgramVersion("1..1"));
    utassert(!IsValidProgramVersion("1.1\r\n.1"));

    utassert(CompareProgramVersion("0.9.3.900", "0.9.3") > 0);
    utassert(CompareProgramVersion("1.09.300", "1.09.3") > 0);
    utassert(CompareProgramVersion("1.9.1", "1.09.3") < 0);
    utassert(CompareProgramVersion("1.2.0", "1.2") == 0);
    utassert(CompareProgramVersion("1.3.0", "2662") < 0);
}

static void hexstrTest() {
    u8 buf[6] = {1, 2, 33, 255, 0, 18};
    u8 buf2[6]{};
    AutoFreeStr s = _MemToHex(&buf);
    utassert(str::Eq(s, "010221ff0012"));
    bool ok = _HexToMem(s, &buf2);
    utassert(ok);
    utassert(memeq(buf, buf2, sizeof(buf)));

    FILETIME ft1, ft2;
    GetSystemTimeAsFileTime(&ft1);
    s.Set(_MemToHex(&ft1));
    _HexToMem(s, &ft2);
    DWORD diff = FileTimeDiffInSecs(ft1, ft2);
    utassert(0 == diff);
    utassert(FileTimeEq(ft1, ft2));

    s.Set(str::MemToHex(nullptr, 0));
    utassert(str::Eq(s, ""));
    ok = str::HexToMem(s, nullptr, 0);
    utassert(ok);
}

static void assertSerializedColor(COLORREF c, const char* s) {
    TempStr s2 = SerializeColorTemp(c);
    utassert(str::Eq(s2, s));
}

static void colorTest() {
    COLORREF c = 0;
    bool ok = ParseColor(&c, "0x01020304");
    utassert(ok);
    assertSerializedColor(c, "#01020304");

    ok = ParseColor(&c, "#01020304");
    utassert(ok);
    assertSerializedColor(c, "#01020304");

    COLORREF c2 = MkColor(2, 3, 4, 1);
    assertSerializedColor(c2, "#01020304");
    utassert(c == c2);

    c2 = MkColor(5, 7, 6, 8);
    assertSerializedColor(c2, "#08050706");
    ok = ParseColor(&c, "#08050706");
    utassert(ok);
    utassert(c == c2);
}

static void assertGoToNextPage3(int cmdId) {
    auto cmd = FindCustomCommand(cmdId);
    utassert(cmd->origId == CmdGoToNextPage);
    auto arg = GetCommandArg(cmd, kCmdArgN);
    utassert(arg->intVal == 3);
}

void parseCommandsTest() {
    CommandArg* arg;

    {
        auto cmd = CreateCommandFromDefinition(" CmdCreateAnnotHighlight   #00ff00 openEdit copytoclipboard");
        utassert(cmd->origId == CmdCreateAnnotHighlight);

        arg = GetCommandArg(cmd, kCmdArgColor);
        utassert(arg != nullptr);
        arg = GetCommandArg(cmd, kCmdArgOpenEdit);
        utassert(arg != nullptr);
        utassert(GetCommandBoolArg(cmd, kCmdArgOpenEdit, false) == true);
        utassert(GetCommandBoolArg(cmd, kCmdArgCopyToClipboard, false) == true);
    }
    {
        auto cmd = CreateCommandFromDefinition(" CmdCreateAnnotHighlight   #00ff00 OpenEdit=yes");
        utassert(cmd->origId == CmdCreateAnnotHighlight);

        utassert(GetCommandArg(cmd, kCmdArgColor) != nullptr);
        utassert(GetCommandArg(cmd, kCmdArgOpenEdit) != nullptr);
        utassert(GetCommandBoolArg(cmd, kCmdArgOpenEdit, false) == true);
    }
    {
        {
            auto cmd = CreateCommandFromDefinition("CmdGoToNextPage 3");
            assertGoToNextPage3(cmd->id);
        }
        {
            auto cmd = CreateCommandFromDefinition("CmdGoToNextPage n 3");
            assertGoToNextPage3(cmd->id);
        }
        {
            auto cmd = CreateCommandFromDefinition("CmdGoToNextPage n: 3");
            assertGoToNextPage3(cmd->id);
        }
        {
            auto cmd = CreateCommandFromDefinition("CmdGoToNextPage n=3");
            assertGoToNextPage3(cmd->id);
        }
    }
    {
        const char* argStr = R"("C:\Program Files\FoxitReader\FoxitReader.exe" /A page=%p "%1)";
        const char* s = str::JoinTemp("CmdExec   ", argStr);
        auto cmd = CreateCommandFromDefinition(s);
        utassert(cmd->origId == CmdExec);
        auto cmd2 = FindCustomCommand(cmd->id);
        utassert(cmd == cmd2);
        arg = GetCommandArg(cmd, kCmdArgExe);
        utassert(str::Eq(arg->strVal, argStr));
    }
    {
        const char* argStr = R"("C:\Program Files\FoxitReader\FoxitReader.exe" /A page=%p "%1)";
        const char* s = str::JoinTemp("CmdExec  filter: *.jpeg ", argStr);
        auto cmd = CreateCommandFromDefinition(s);
        utassert(cmd->origId == CmdExec);
        auto cmd2 = FindCustomCommand(cmd->id);
        utassert(cmd == cmd2);
        arg = GetCommandArg(cmd, kCmdArgExe);
        utassert(str::Eq(arg->strVal, argStr));
        arg = GetCommandArg(cmd, kCmdArgFilter);
        utassert(str::Eq(arg->strVal, "*.jpeg"));
    }
}

static void TestUltraRetention() {
    constexpr uint64_t activity = 10000;
    utassert(UltraStandDownAt(activity, 0, 0, kUltraIdleDefaultSeconds) == 910000);
    utassert(UltraStandDownAt(activity, 250000, 0, kUltraIdleDefaultSeconds) == 910000);
    utassert(UltraStandDownAt(activity, 0, 500000, 60) == 800000);
    utassert(UltraStandDownAt(activity, 500000, 0, 60) == 800000);
    utassert(UltraStandDownAt(activity, 850000, 0, kUltraIdleDefaultSeconds) == 1150000);
    utassert(UltraStandDownAt(activity, 850000, 920000, kUltraIdleDefaultSeconds) == 1220000);
    utassert(UltraStandDownAt(activity, 850000, 920000, kUltraIdleDefaultSeconds, 600) == 1520000);
    utassert(UltraStandDownAt(activity, 850000, 920000, kUltraIdleDefaultSeconds, 30) == 1220000);

    const auto oldestTab = UltraRankBitmap(false, false, 100, 20, 21, 21, false, 300);
    const auto newerTab = UltraRankBitmap(false, false, 200, 20, 21, 1, false, 1);
    const auto otherWindow = UltraRankBitmap(true, false, 50, 20, 21, 1, false, 1);
    const auto farBehind = UltraRankBitmap(true, true, 300, 20, 21, 1, false, 500);
    const auto nearBehind = UltraRankBitmap(true, true, 300, 20, 21, 19, false, 1);
    const auto farAhead = UltraRankBitmap(true, true, 300, 20, 21, 300, false, 1);
    const auto nearAhead = UltraRankBitmap(true, true, 300, 20, 21, 22, false, 1);
    utassert(oldestTab < newerTab);
    utassert(newerTab < otherWindow);
    utassert(otherWindow < farBehind);
    utassert(farBehind < nearBehind);
    utassert(nearBehind < farAhead);
    utassert(farAhead < nearAhead);
}

static void TestUltraOverview() {
    const std::vector<SizeF> regular(5, SizeF(100, 140));
    const Size gap(20, 30);
    const ultra::OverviewGrid book(regular, true);
    const auto bookLayout = book.Layout(1, 2, gap, false);
    utassert(bookLayout.size == Size(420, 310));
    utassert(bookLayout.pages[0] == Rect(100, 0, 100, 140));
    utassert(bookLayout.pages[1] == Rect(220, 0, 100, 140));
    utassert(bookLayout.pages[2] == Rect(320, 0, 100, 140));
    utassert(bookLayout.pages[3] == Rect(0, 170, 100, 140));
    utassert(ultra::OverviewSpreadIndex(3, true) == 1 && ultra::OverviewFirstPage(1, true) == 2);

    const ultra::OverviewGrid facing(regular, false);
    const auto facingLayout = facing.Layout(1, 2, gap, false);
    utassert(facingLayout.pages[0] == Rect(0, 0, 100, 140));
    utassert(facingLayout.pages[3] == Rect(320, 0, 100, 140));
    utassert(facingLayout.pages[4] == Rect(0, 170, 100, 140));
    utassert(ultra::OverviewSpreadIndex(3, false) == 1 && ultra::OverviewFirstPage(1, false) == 3);

    const auto mirrored = book.Layout(1, 2, gap, true);
    utassert(mirrored.pages[0] == Rect(220, 0, 100, 140));
    utassert(mirrored.pages[1] == Rect(100, 0, 100, 140));
    utassert(mirrored.pages[2] == Rect(0, 0, 100, 140));
    utassert(mirrored.pages[3] == Rect(320, 170, 100, 140));

    const ultra::OverviewGrid mixed({{240, 130}, {80, 170}, {110, 120}, {100, 140}, {90, 150}}, true);
    const auto mixedLayout = mixed.Layout(1, 2, gap, false);
    utassert(mixedLayout.size == Size(500, 350));
    utassert(mixedLayout.pages[0] == Rect(0, 0, 240, 130));
    utassert(mixedLayout.pages[1] == Rect(300, 0, 80, 170));
    utassert(mixedLayout.pages[2] == Rect(380, 0, 110, 120));
    utassert(mixedLayout.pages[3] == Rect(20, 200, 100, 140));

    utassert(book.Columns(1, 190, gap.dx) == 1);
    const auto oneColumn = book.Layout(1, 1, gap, false);
    utassert(oneColumn.size == Size(200, 480));
    utassert(oneColumn.pages[2].y == 170 && oneColumn.pages[4].y == 340);
    const double widthZoom = book.FitWidth(2, 380, gap.dx);
    utassert_fequal(widthZoom, 0.9);
    utassert(book.Columns(widthZoom, 380, gap.dx) == 2);

    const auto fitHeight = book.FitPage(Size(420, 282), gap, 0.1, 10);
    utassert(fitHeight.columns == 2);
    utassert_fequal(fitHeight.zoom, 0.9);
    utassert(book.Measure(fitHeight.zoom, fitHeight.columns, gap) == Size(380, 282));
    const auto fitWidth = book.FitPage(Size(330, 500), gap, 0.1, 10);
    utassert(fitWidth.columns == 1);
    utassert_fequal(fitWidth.zoom, 440.0 / 420);
    const auto tooSmall = book.FitPage(Size(10, 10), gap, 0.1, 10);
    utassert(tooSmall.columns == 1 && tooSmall.zoom == 0.1);
}

static void TestEditorArgs() {
    utassert(IsValidEditorPath("chapters/first*chapter.tex", true));
    utassert(IsValidEditorPath("C:\\Work\\chapter one.tex"));
    utassert(IsValidEditorPath("\\\\server\\share\\chapter one.tex"));
    utassert(!IsValidEditorPath("chapter?.tex"));
    utassert(!IsValidEditorPath("chapter\t.tex"));
    utassert(!IsValidEditorPath("chapter\".tex"));
    utassert(!IsValidEditorPath("chapter.tex:stream"));
    utassert(!IsValidEditorPath("C:\\Work\\"));

    const char* path = "C:\\Work\\chapter one.tex";
    AutoFreeStr expanded(ExpandEditorArgs("editor -g \"%f\":%l:%c %% %", path, 12, 3));
    utassert(str::Eq(expanded, "editor -g \"C:\\Work\\chapter one.tex\":12:3 % %"));
    expanded = ExpandEditorArgs("editor -g %f:%l:%c", path, 12, 3);
    utassert(str::Eq(expanded, "editor -g \"C:\\Work\\chapter one.tex\":12:3"));
    expanded = ExpandEditorArgs("editor /ddecmd \"[goto('%f', '%l')]\"", path, 12, 3);
    utassert(str::Eq(expanded, "editor /ddecmd \"[goto('C:\\Work\\chapter one.tex', '12')]\""));
}

void SumatraPDF_UnitTests() {
    TestEditorArgs();
    TestUltraRetention();
    TestUltraOverview();
    parseCommandsTest();
    colorTest();
    BenchRangeTest();
    ParseCommandLineTest();
    versioncheck_test();
    hexstrTest();
}
