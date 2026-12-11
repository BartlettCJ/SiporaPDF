# Contributing to SiporaPDF

SiporaPDF is a small personal project, maintained by one person. Contributions are welcome, and the
most useful ones are often the simplest: a clear bug report, a document that SiporaPDF shows wrongly, or a correction
to the manual.

## Issues

Please report bugs and ideas in the [issue tracker](https://github.com/BartlettCJ/SiporaPDF/issues). Include the
version from **Help > About**, your Windows version, and the steps that show the problem. If a document is needed, a
small file made for the purpose is best; please do not attach documents that contain anything private.

Security problems are reported privately instead: see [SECURITY.md](SECURITY.md).

## Before you write code

SiporaPDF follows the SumatraPDF 3.6 release line and its maintenance fixes, not SumatraPDF's current development
branch, which has been largely rewritten. The aim is a fast, dependable viewer rather than many new features, so for
anything larger than a fix, please open an issue first to talk it over.

If your fix applies to SumatraPDF as well, please consider offering it to the
[SumatraPDF project](https://github.com/sumatrapdfreader/sumatrapdf) too.

## How the fork's changes are kept

SiporaPDF needs to keep taking fixes from SumatraPDF, so changes to SumatraPDF's own files are kept small and easy to
merge:

- **New code goes in new files.** SiporaPDF's own sources are `src/Sipora*.h` and `src/Sipora*.cpp`; the performance
  features use `src/Ultra*`, an earlier name for the same work. Upstream files get the smallest change that connects
  the new code.
- **Every upstream file SiporaPDF changes is recorded** in [sipora/docs/FORK-CHANGES.md](sipora/docs/FORK-CHANGES.md),
  under a heading for the feature or fix, with one line saying what changed in that file. If your change touches an
  upstream file, add or update its line.
- **Vendored libraries** in `ext/` and `mupdf/` record their version and source in `ext/versions.txt`. A library
  that is added, removed or updated also needs its notice in
  [sipora/THIRD-PARTY-NOTICES.md](sipora/THIRD-PARTY-NOTICES.md) and `sipora/licenses/`; check them with
  `python sipora/tools/check_notices.py`.
- **Settings** are defined in `cmd/gen-settings.ts`; keep `src/Settings.h` and the settings reference in
  `docs/md/Advanced-options-settings.md` in step with it.
- **The Visual Studio projects** in `vs2022/` come from `premake5.lua` and `premake5.files.lua`, with SiporaPDF's
  build settings added to the checked-in files. A new source file goes in the Premake lists and in the matching
  `vs2022` (and `vs2026`) project and filter files.
- The SumatraPDF project and file names (`SumatraPDF.sln`, `src/SumatraPDF.cpp` and so on) stay as they are, so that
  upstream changes still apply.
- Code follows the style of the surrounding code; `.clang-format` in the repository root formats the C++ files in
  `src`. Vendored library code keeps its own style.

## Building and testing

You need Visual Studio 2022 with the "Desktop development with C++" workload (MSVC v143) and the Windows SDK
(releases use 10.0.26100.0). From a Developer Command Prompt for VS 2022, in the repository root:

```bat
msbuild vs2022\SumatraPDF.sln /t:SumatraPDF;SumatraPDF-dll;test_util /p:Configuration=Release /p:Platform=x64 /m
out\rel64\test_util.exe
```

- `SumatraPDF` builds the portable viewer, `out\rel64\SiporaPDF.exe`.
- `SumatraPDF-dll` builds `libmupdf.dll` and the installer, which runs the viewer from that DLL. A change that calls
  a MuPDF function the viewer did not use before also needs that function exported in `src/libmupdf.def`, so build
  both targets.
- `test_util` runs the unit tests. They should all pass.

Please also open a few documents of the kinds your change affects in the built viewer. To keep your normal settings
out of the way, start it with a separate settings folder:

```bat
out\rel64\SiporaPDF.exe -appdata %TEMP%\sipora-test document.pdf
```

A plain MSBuild build leaves the version number unchanged. Please do not change `src/SiporaVersion.h` in a
contribution; it is advanced when a release is built.

### The manual

The manual's sources are in `docs/md`, and the viewer embeds them from `docs/manual.dat`. After editing a page, run
these from the repository root, with Python 3.11 or later and `markdown-it-py` 4.2.0:

```bat
python sipora/tools/build_manual.py
python sipora/tools/build_manual.py --check
```

The first command rebuilds `docs/manual.dat`; the second checks the links.

## Commits and pull requests

- Keep each commit to one topic, and say in the message what changed and why.
- Test files should be small and made for the purpose. Please keep personal documents, local paths and settings files
  out of commits.
- Contributions are accepted under the licence of the files they change: the GNU GPL version 3 for most of the code,
  or the Simplified BSD licence for `src/utils` and `src/mui`.
