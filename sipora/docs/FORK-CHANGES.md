# SiporaPDF changes to upstream files

## Spread overview and fast scrolling

- `cmd/gen-settings.ts` and `src/Settings.h` define and serialize the Shift+wheel multiplier.
- `src/Canvas.cpp` routes Shift+wheel input to the existing vertical scrolling paths when the view has no horizontal overflow.
- `src/MainWindow.h` holds the accelerated wheel remainder independently of the normal wheel remainder.
- `cmd/gen-commands.ts`, `src/Commands.h` and `src/Commands.cpp` register the Spread overview command.
- `src/Accelerators.cpp` binds Ctrl+9 to the overview toggle.
- `src/Menu.cpp` adds and updates the View menu entry.
- `src/CommandPalette.cpp` exposes the overview toggle state in the palette.
- `src/DisplayModel.h` declares the transient overview state and view hooks.
- `src/DisplayModel.cpp` dispatches overview layout, zoom, navigation, visibility, rendering and persistence.
- `src/Canvas.cpp` also handles overview scrolling and double-click, and suppresses frames and proofing labels in the grid.
- `src/SumatraPDF.cpp` dispatches the command, uses document scrollbars, and routes overview zoom and Page Up/Down.
- `src/SumatraUnitTests.cpp` exercises overview pairing, geometry, direction and zoom.
- `premake5.files.lua` includes the overview sources in the application and utility tests.
- The `vs2022` project and filter files for `SumatraPDF`, `SumatraPDF-dll` and `test_util` include the new sources.

## Offline manual

- `docs/md/` contains the adapted upstream text and screenshots. `docs/md/index.md` supplies the shared navigation and `docs/md/About-this-manual.md` records attribution and licensing.
- `docs/manual.dat` is regenerated with `sipora/tools/build_manual.py` and checked in for the existing resource build. `cmd/gen-docs.ts` and `cmd/gen-docs-website.ts` both invoke that pipeline. The upstream Notion stylesheet and favicon are replaced by local assets under `docs/md/assets/`.
- `src/SumatraPDF.cpp` and `src/SumatraPDF.h` expose local topic routing and extract the embedded manual into a profile-specific, content-keyed directory. The existing viewer resource format is unchanged.
- `src/Menu.cpp` and `src/CommandPalette.cpp` list the local Help commands. The retired website commands still resolve locally when invoked through an older shortcut or command ID.
- `src/HomePage.cpp`, `src/HomePage.h` and `src/CanvasAboutUI.cpp` route the About manual and support links to local topics in both the dialog and the start canvas. `src/SumatraStartup.cpp` routes DLL, installer usage and administrator help locally.
- `src/Settings.h` and its generator, `cmd/gen-settings.ts`, point readers of the settings file to the local Advanced options reference.

## UnRAR removal

- `src/utils/Archive.cpp` uses unarr for all RAR reads and frees the entry buffer on extraction failure.
- `src/utils/Archive.h` drops the private UnRAR state and the archive path argument used by that code.
- `src/AppTools.cpp` drops the disabled UnRAR DLL extraction code.
- `src/Uninstaller.cpp` drops the legacy UnRAR DLL names.
- `cmd/build-with-mingw.ts` drops the UnRAR library from the MinGW build.
- `cmd/scripts/test-unarr.py` names the remaining unarr test script correctly in usage output.
- `premake5.lua` drops the UnRAR project and the links to it.
- `premake5.files.lua` drops the UnRAR source list.
- `ext/versions.txt` drops the inventory entry for the removed library.
- Every file under `ext/unrar/` is removed so the restricted library is absent from the source distribution.
- `vs2022/unrar.vcxproj` and `vs2026/unrar.vcxproj` are removed with the library.
- `vs2022/SumatraPDF.sln` drops the UnRAR project and its configuration entries.
- `vs2026/SumatraPDF.slnx` drops the UnRAR project.
- `vs2022/SumatraPDF.vcxproj` and `vs2026/SumatraPDF.vcxproj` drop the viewer's UnRAR reference.
- `vs2022/SumatraPDF-dll.vcxproj` and `vs2026/SumatraPDF-dll.vcxproj` drop the viewer DLL's UnRAR reference.
- `vs2022/PdfFilter.vcxproj` and `vs2026/PdfFilter.vcxproj` drop the search filter's UnRAR reference.
- `vs2022/PdfPreview.vcxproj` and `vs2026/PdfPreview.vcxproj` drop the preview handler's UnRAR reference.

## Release identity and coexistence

| File | Fork change |
| --- | --- |
| cmd/gen-commands.ts | Preserve command slots after removing dormant service commands. |
| cmd/gen-flags.ts | Remove the retired shell-integration and self-update options. |
| cmd/gen-settings.ts | Generate the SiporaPDF settings header and the opt-in diagnostics default. |
| premake5.lua | Remove Windows shell extension dependencies and payload entries from viewer builds. |
| src/AppSettings.cpp | Use the SiporaPDF settings filename. |
| src/AppTools.cpp | Select the new per-user or explicitly portable profile. |
| src/CommandPalette.cpp | Remove retired service commands from the palette. |
| src/Commands.cpp | Update product labels and omit retired commands from lookup tables. |
| src/Commands.h | Reserve retired command IDs. |
| src/CrashHandler.cpp | Remove remote crash and symbol services and keep local crash handling. |
| src/CrashHandler.h | Remove remote symbol API declarations. |
| src/Flags.cpp | Remove retired switches and scope instance reuse. |
| src/Flags.h | Remove state for retired switches. |
| src/HomePage.cpp | Display build provenance and link to project, upstream credit and bundled notices. |
| src/Installer.cpp | Use owned installation paths, a restricted payload and scope-specific shortcuts. Finalize setup logs before opening them in interactive mode. |
| src/Installer.h | Declare the scoped setup and ownership APIs. |
| src/InstallerCommon.cpp | Enforce directory ownership and allocate unique setup staging paths. |
| src/Menu.cpp | Remove dormant service menu items. |
| src/RegistryInstaller.cpp | Register additive, namespaced file associations and Windows Apps metadata; remove the app key on uninstall only when empty. |
| src/SearchAndDDE.cpp | Accept the namespaced copy-data message tag. |
| src/SearchAndDDE.h | Define the SiporaPDF DDE server and topic. |
| src/Settings.h | Use the SiporaPDF settings header and opt-in diagnostics default. |
| src/SumatraConfig.cpp | Format the shared build version and provenance. |
| src/SumatraConfig.h | Expose the executable identity and build information. |
| src/SumatraPDF.cpp | Scope restrictions, logs and support data, and remove dormant runtime routes. |
| src/SumatraPDF.rc | Stamp product metadata and embed notices. |
| src/SumatraStartup.cpp | Dispatch setup safely, print version information and scope instance reuse. |
| src/Uninstaller.cpp | Prove scope and ownership before narrow file and registration removal. |
| src/Version.h | Include SiporaPDF constants while preserving the upstream version macros. |
| src/libmupdf.def | Export the annotation runner already called by the maintenance viewer. |
| src/libmupdf.rc | Stamp the DLL's SiporaPDF product metadata. |
| src/tools/test_util.cpp | Check directory-path validation, missing install paths, names, version formatting and setup log bytes. |
| src/utils/FileUtil.cpp | Keep ordinary-length paths unprefixed when the target does not exist yet. |
| src/utils/Log.cpp | Namespace and disable the developer pipe by default. Write UTF-8 log files with a BOM and CRLF. |
| src/utils/Log.h | Expose file logging controls for finalizing and saving setup logs. |
| vs2022/SumatraPDF-dll.vcxproj | Build the branded installer with the MuPDF DLL payload. |
| vs2022/SumatraPDF.sln | Remove the release viewers' shell-extension build dependencies. |
| vs2022/SumatraPDF.vcxproj | Stamp the portable product executable. |

## Vendored decoder security backports

- `ext/brotli/c/dec/decode.c` and `ext/brotli/c/include/brotli/decode.h` carry Google's Brotli 1.1.1 fix for CVE-2026-111497 on the existing split sources. `ext/versions.txt` and `sipora/THIRD-PARTY-NOTICES.md` record the backport.
- `ext/jbig2dec/jbig2_image.c` checks the requested height before resizing a bitmap at the same width, following SumatraPDF `ed3163be8f`. `ext/versions.txt` records the guard and matches the version declared by the bundled header.
- `mupdf/source/xps/xps-doc.c` caps nesting in the metadata walker at 256 levels, following SumatraPDF `3d1747e7c4`. `ext/versions.txt` records the backport to MuPDF 1.27.0.
- `ext/libdjvu/DataPool.cpp` documents the scoped lock that protects the file-stream reference during copying. The bundled snapshot already carries this change from SumatraPDF `ff546be24e`, equivalent to the protection restored by `29644e330c`. `ext/versions.txt` records the existing fix.

## Ebook parser hardening

- `src/MobiDoc.cpp` validates MOBI headers, EXTH bounds and record indices, and limits PalmDOC and HUFF/CDIC decompression. Initial text allocation is proportional to the available records.
- `src/PalmDbReader.cpp` rejects an incomplete PDB record table before reading entries.
- `src/utils/BitReader.cpp` validates reads and advances without overflowing the bit position.
- `ext/gumbo-parser/src/parser.c` destroys parse subtrees iteratively without extra allocation. `mupdf/source/fitz/xml.c` bounds Gumbo-to-XML conversion depth and releases the pooled Gumbo tree in bulk.
- `mupdf/source/html/mobi.c` checks the record table and rejects PalmDOC commands that overrun their text block in MuPDF's registered MOBI handler.

## Ebook layout and rendering

- `src/utils/CssParser.cpp` recognizes legacy ebook CSS property names followed by whitespace or comments before the colon. `src/utils/tests/CssParser_ut.cpp` exercises both forms.
- `src/HtmlFormatter.cpp` advances when a glyph exceeds an empty line, preserving UTF-8 character boundaries. `src/mui/TextRender.cpp` avoids measuring an empty prefix and returns a one-character fit when appropriate.
- `src/EngineEbook.cpp` synchronizes page element caching and checks page and image lookups.
- `src/EngineMupdf.cpp` releases the PalmDOC conversion object after copying its HTML.
- `mupdf/source/html/{html-layout.c,html-imp.h,html-doc.c,epub-doc.c}` count pages by drawn content, excluding trailing margins.
- `mupdf/source/html/epub-doc.c` puts explicitly non-linear spine items after the reading order and keeps their destinations available.
- `src/MobiDoc.cpp`, `src/MobiDoc.h` and `src/EbookFormatter.cpp` resolve KF8 image resources and display standalone fixed-layout image books using the legacy MOBI paginator.
