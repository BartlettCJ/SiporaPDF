# SiporaPDF changes to upstream files

## HEIF and AVIF decoding

- `ext/heicdec` and `ext/dav1d` take the decoder amalgamation and dav1d 1.5.5 from SumatraPDF master. `ext/libheif` is removed and `ext/versions.txt` records the replacement.
- `src/utils/AvifReader.cpp`, `src/utils/AvifReader.h` and `src/utils/GdiPlusUtil.cpp` probe and decode the primary image with heicdec and pass the BGRA pixels, including alpha, to GDI+.
- `src/utils/GuessFileType.cpp` recognizes HEIF and AVIF major and compatible brands within the bounded `ftyp` box. It and `src/SumatraPDF.cpp` include the `.heif` extension in filename detection and the Open dialog.
- `premake5.lua`, `premake5.files.lua` and `cmd/build-with-mingw.ts` build heicdec and the updated dav1d. The VS 2022 and VS 2026 solutions and projects for `libmupdf`, `mupdf-libs`, `utils`, `SumatraPDF` and the codec libraries mirror the change. `src/libmupdf.def` exports the heicdec API used by the DLL-linked viewer.
- `src/SiporaNotices.inc`, `sipora/THIRD-PARTY-NOTICES.md` and `sipora/licenses/` record the heicdec and dav1d notices.

## Icon-only About header

- `src/HomePage.cpp` draws the app icon from its existing Windows icon resource above the application name and version.
- `src/SumatraPDF.rc` and `src/resource.h` drop the two About banner resources.

## Settings names

- `cmd/gen-settings.ts` and `src/Settings.h` declare the current on-disk names and aliases for eleven settings.
- `src/utils/SettingsUtil.h` and `src/utils/SettingsUtil.cpp` read the legacy scalar aliases and remove them from the next save.
- `src/UpdateCheck.h` uses the current product name in the updater comment.
- `docs/md/Idle-recovery.md`, `docs/md/Missed-pages.md`, `docs/md/Page-cache.md` and `docs/md/UI-scale.md` show the current settings names.

## Manual follow-ups

- `docs/md/Keyboard-shortcuts.md` documents spread overview, missed-page review and the Shift+wheel behavior.
- `docs/md/Commands.md` lists the spread overview command.
- `docs/md/Advanced-options-settings.md` lists SiporaPDF settings with defaults and accepted values.
- `docs/manual.dat` embeds the updated manual pages.

## Release packaging

- `premake5.lua` and both Visual Studio versions of `SumatraPDF.vcxproj`, `SumatraPDF-dll.vcxproj` and `libmupdf.vcxproj` record only the PDB basename in Release binaries.
- `ext/libdjvu/GException.h`, `ext/libdjvu/ddjvuapi.cpp` and `ext/libdjvu/miniexp.cpp` use filename-only diagnostics in Release builds. `src/EnginePs.cpp` logs the source filename directly.
- `ext/unarr/common/unarr-imp.h` and `ext/unarr/common/unarr.c` report function names and line numbers in diagnostics.

## Kindle Print Replica

- `src/EngineCreate.cpp` probes for Kindle Print Replica before dispatching by extension. `src/MobiDoc.cpp` reads the Kindle records with the existing PalmDOC decoder and rejects encrypted wrappers. The `src/SiporaPrintReplica.*` adapter validates the wrapper and selects the embedded PDF, following upstream `c191dc5c8c`, `8862ae401a`, `c12daff862` and `c5f9746c61`.
- `src/EngineAll.h`, `src/EngineMupdf.cpp` and `src/EngineMupdf.h` open and clone the PDF in memory under the Kindle file's path and keep annotation writes off the wrapper.
- `src/utils/GuessFileType.cpp` adds `.azw4` to the MOBI extensions. `src/SumatraPDF.cpp` adds the Kindle extensions to the Open dialog and saves the extracted PDF through Save As. The installer already registers `.azw4` in `src/RegistryInstaller.cpp`.
- `premake5.files.lua`, `cmd/build-with-mingw.ts` and the `vs2022` and `vs2026` project and filter files for `SumatraPDF` and `SumatraPDF-dll` include the adapter.
- `docs/md/Supported-document-formats.md` and `docs/manual.dat` list unencrypted Kindle Print Replica support.

## Shared security and stability fixes

- `src/AppTools.cpp`, `src/PdfSync.cpp` and `src/SearchAndDDE.cpp` validate inverse-search paths and preserve editor template quoting.
- `ext/synctex/synctex_parser.c` parses decimal values independently of the application locale and preserves quoted metadata filenames.
- `src/SumatraUnitTests.cpp` covers editor argument expansion and path validation.
- `src/SearchAndDDE.cpp` refuses external viewer, editor and configured launch actions from DDE and copy-data commands after resolving aliases. `src/utils/WinUtil.cpp` bounds DDE string decoding to the supplied block.
- `src/ExternalViewers.cpp` checks disk permission and tab availability before launching a configured program. `src/CommandPalette.cpp` and `src/Menu.cpp` apply command permissions before document-dependent visibility rules.
- `src/EngineMupdf.cpp` bounds page-label arithmetic, requires a PDF outer document for embedded streams and keeps the per-thread context registry alive across engine lifetimes.
- `src/SearchAndDDE.cpp` and `src/MainWindow.h` clear the find worker's progress callback before completion and coordinate cancellation with document switching.
- `src/Print.cpp`, `src/MainWindow.h` and `src/SumatraPDF.cpp` keep print abort cookies alive until rendering returns, clean up failed worker starts and reset the dialog's remembered copy count.
- `src/utils/ThreadUtil.cpp` releases callback storage when Windows cannot create the worker thread.

## Setup and Windows launch

- `src/MuPDF_Exports.cpp` uses MuPDF's current infinite rectangle bounds for the DLL-backed viewer's first-page display-list replay.
- `src/utils/LzmaSimpleArchive.cpp` validates member paths before extraction and publishes entries only after the archive passes validation. `src/tools/test_util.cpp` covers the Windows name rules.
- `src/Installer.h` and `src/InstallerCommon.cpp` define and create protected staging directories for temporary uninstall workers.
- `src/Uninstaller.cpp` launches the worker from protected staging, schedules its removal and preserves a retry path when an installed file is locked.
- `src/utils/WinUtil.cpp` quotes the executable path in the non-elevated launch fallback. `src/ExternalViewers.cpp` resolves configured executable paths and quotes the document argument for viewer commands without a template.

## Document-format hardening

- `ext/CHMLib/chm_lib.c` checks CHM directory traversal, object ranges, reset tables and decompression cache validity.
- `ext/CHMLib/lzx.c` bounds bitstream reads, Huffman tables, match copies and frame output.
- `src/ChmFile.cpp` validates resource reads and bounds metadata strings and records for both CHM renderers.
- `src/wingui/HtmlWindow.cpp` checks legacy resource lookup IDs and owns the response buffer through COM reads.
- `src/utils/ByteReader.cpp` and `src/utils/ByteReader.h` bound reads and structure unpacking without offset wraparound.
- `src/utils/GdiPlusUtil.cpp` validates EXIF Orientation properties and bounds JPEG segments, TIFF directories and JPEG 2000 boxes.
- `src/utils/Archive.cpp` and `src/SiporaRar5.cpp` share entry-count, per-member and total expansion limits.
- `ext/unarr/_7z/_7z.c`, `ext/unarr/rar/rar.c`, `ext/unarr/tar/tar.c`, `ext/unarr/tar/tar.h` and `ext/unarr/tar/parse-tar.c` bound allocations, sizes and skipped metadata before they reach the wrapper.
- `src/tools/test_util.cpp` verifies archive budget boundaries without allocating expanded payloads.
- `src/EngineImages.cpp` renders placeholders for unreadable pages and releases page references on allocation failures.
- `src/utils/GuessFileType.cpp` and `src/utils/GuessFileType.h` identify Office Open XML packages by their main parts. `src/EngineCreate.cpp` checks for Office packages before dispatching `.xps` and `.oxps` files.
- `src/AppSettings.cpp`, `src/SumatraPDF.cpp` and `src/DisplayModel.cpp` keep the screen DPI positive when settings contain a negative override.
- `ext/libdjvu/MMRDecoder.cpp` rejects a previous-run cursor below the start of its scanline buffer.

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

## Offline CHM rendering

- `cmd/gen-settings.ts` defaults to the built-in CHM renderer and explains the Windows browser option.
- `src/Settings.h` mirrors the generator's default and setting description.
- `src/SumatraPDF.cpp` gates the Windows CHM controller on explicit opt-in and points to the setting on load errors.
- `docs/md/Advanced-options-settings.md` documents the default and the browser engine's web access.
- `docs/manual.dat` embeds the updated settings reference.

## RAR 5 comics

- `src/EngineImages.cpp` enables the RAR 5 fallback for viewer file and stream loads.
- `src/utils/Archive.cpp` tries the optional fallback after unarr and dispatches its entry reads through the existing archive interface.
- `src/utils/Archive.h` declares the optional RAR backend hooks.
- `ext/versions.txt` records libarchive and its upstream release.
- `premake5.lua` defines the static libarchive library and links it to the two viewer targets.
- `premake5.files.lua` adds the viewer's RAR 5 adapter sources.
- `vs2022/SumatraPDF.sln` lists the libarchive project and its configuration mappings.
- `vs2022/SumatraPDF.vcxproj` compiles the adapter and links libarchive in the viewer.
- `vs2022/SumatraPDF.vcxproj.filters` lists the adapter files in the viewer.
- `vs2022/SumatraPDF-dll.vcxproj` compiles the adapter and links libarchive in the DLL-backed viewer.
- `vs2022/SumatraPDF-dll.vcxproj.filters` lists the adapter files in the DLL-backed viewer.
- `vs2026/SumatraPDF.slnx` lists the libarchive project.
- `vs2026/SumatraPDF.vcxproj` compiles the adapter and links libarchive in the viewer.
- `vs2026/SumatraPDF.vcxproj.filters` lists the adapter files in the viewer.
- `vs2026/SumatraPDF-dll.vcxproj` compiles the adapter and links libarchive in the DLL-backed viewer.
- `vs2026/SumatraPDF-dll.vcxproj.filters` lists the adapter files in the DLL-backed viewer.
- `docs/md/Supported-document-formats.md` documents RAR 5 support and multi-volume limits.
- `docs/manual.dat` embeds the updated supported-formats page.

## JPEG XL images

- `src/utils/GuessFileType.cpp` recognizes the JXL extension and both JPEG XL signatures.
- `src/utils/GuessFileType.h` declares the JPEG XL image kind.
- `src/utils/GdiPlusUtil.cpp` dispatches JPEG XL pixel and size reads through the new reader.
- `src/EngineImages.cpp` enables JPEG XL in the image engine.
- `src/RegistryInstaller.cpp` adds .jxl to the image associations.
- `src/SumatraPDF.cpp` includes .jxl in the Open dialog's Images filter.
- `ext/versions.txt` records the upstream jxldec snapshot.
- `premake5.lua` builds and links jxldec with the image utilities.
- `cmd/build-with-mingw.ts` supplies the codec and its reader to the MinGW image utilities.
- `vs2022/SumatraPDF.sln` lists the jxldec project and its configuration mappings.
- `vs2022/utils.vcxproj` compiles the reader and links it to jxldec.
- `vs2026/SumatraPDF.slnx` lists the jxldec project.
- `vs2026/utils.vcxproj` compiles the reader and links it to jxldec.
- `docs/md/Supported-document-formats.md` lists JPEG XL and its first-frame behavior.
- `docs/manual.dat` embeds the updated supported-formats page.

## HTML parser fixture lifetime

- `src/utils/tests/TrivialHtmlParser_ut.cpp` keeps the fixture alive through assertions against the in-place parser's results.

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
| src/libmupdf.def | Export the annotation runner already called by the maintenance viewer, and `pdf_to_int64` for bounded page labels. |
| src/libmupdf.rc | Stamp the DLL's SiporaPDF product metadata. |
| src/tools/test_util.cpp | Check directory-path validation, missing install paths, names, version formatting and setup log bytes. |
| src/utils/FileUtil.cpp | Keep ordinary-length paths unprefixed when the target does not exist yet. |
| src/utils/Log.cpp | Namespace and disable the developer pipe by default. Write UTF-8 log files with a BOM and CRLF. |
| src/utils/Log.h | Expose file logging controls for finalizing and saving setup logs. |
| vs2022/SumatraPDF-dll.vcxproj | Build the branded installer with the MuPDF DLL payload. |
| vs2022/SumatraPDF.sln | Remove the release viewers' shell-extension build dependencies. |
| vs2022/SumatraPDF.vcxproj | Stamp the portable product executable. |

## Vendored decoder security backports

- `ext/brotli/brotli.c` includes the decoder fix previously backported to Brotli 1.1.0. `ext/jbig2dec/jbig2dec.c` includes the height guard previously backported to the split jbig2dec source.
- `mupdf/source/xps/xps-doc.c` applies the MuPDF 1.28.7 metadata recursion limit of 100, replacing the local limit of 256 from the 1.27.0 integration.
- `ext/libdjvu/DataPool.cpp` documents the scoped lock that protects the file-stream reference during copying. The bundled snapshot already carries this change from SumatraPDF `ff546be24e`, equivalent to the protection restored by `29644e330c`. `ext/versions.txt` records the existing fix.

## Ebook parser hardening

- `src/MobiDoc.cpp` validates MOBI headers, EXTH bounds and record indices, and limits PalmDOC and HUFF/CDIC decompression. Initial text allocation is proportional to the available records.
- `src/PalmDbReader.cpp` rejects an incomplete PDB record table before reading entries.
- `src/utils/BitReader.cpp` validates reads and advances without overflowing the bit position.
- `ext/gumbo-parser/gumbo.c` destroys parse subtrees iteratively without extra allocation, including parser-internal teardown. `mupdf/source/fitz/xml.c` bounds Gumbo-to-XML conversion depth and releases the pooled Gumbo tree in bulk.
- `mupdf/source/html/mobi.c` checks the record table and rejects PalmDOC commands that overrun their text block in MuPDF's registered MOBI handler.

## Ebook layout and rendering

- `src/utils/CssParser.cpp` recognizes legacy ebook CSS property names followed by whitespace or comments before the colon. `src/utils/tests/CssParser_ut.cpp` exercises both forms.
- `src/HtmlFormatter.cpp` advances when a glyph exceeds an empty line, preserving UTF-8 character boundaries. `src/mui/TextRender.cpp` avoids measuring an empty prefix and returns a one-character fit when appropriate.
- `src/EngineEbook.cpp` synchronizes page element caching and checks page and image lookups.
- `src/EngineMupdf.cpp` releases the PalmDOC conversion object after copying its HTML.
- `mupdf/source/html/{html-layout.c,html-imp.h,html-doc.c,epub-doc.c}` count pages by drawn content, excluding trailing margins.
- `mupdf/source/html/epub-doc.c` puts explicitly non-linear spine items after the reading order and keeps their destinations available.
- `src/MobiDoc.cpp`, `src/MobiDoc.h` and `src/EbookFormatter.cpp` resolve KF8 image resources and display standalone fixed-layout image books using the legacy MOBI paginator.

## MuPDF 1.28.7

`mupdf/` uses Artifex tag `1.28.7` (`7f219ad862f17bb33eb1f4f716a8c03c1b588d9e`) and the applicable patches from the SumatraPDF `550c2989fe1cfa3fbefc2c1cacaa39781a4b68e1` vendor tree. `ext/versions.txt` records the accompanying local library versions and revisions. The exact imported file list is available with `git diff-tree --no-commit-id --name-status -r 74a6c662da -- mupdf ext`.

- `mupdf/source/html/css-apply.c`, `mupdf/source/html/html-parse.c`, `mupdf/source/html/html-layout.c`, and `mupdf/source/svg/svg-run.c` reconcile the Artifex 1.28.7 CSS, table, image and SVG edits with the Windows viewer's existing SumatraPDF patches. `mupdf/source/fitz/output-pdfocr.c` also retains the grayscale source-row advance from SumatraPDF.
- `mupdf/include/mupdf/fitz/context.h`, `mupdf/include/mupdf/fitz/display-list.h`, `mupdf/include/mupdf/pdf/crypt.h`, `mupdf/source/fitz/error.c`, `mupdf/source/fitz/image.c`, `mupdf/source/pdf/pdf-crypt.c` and `mupdf/source/tools/pdfinfo.c` omit hooks whose callers are specific to the newer SumatraPDF app.
- `mupdf/source/fitz/font-table.h` restores the embedded Noto fallback selection for the 3.6 Windows build. `mupdf/source/fitz/xml.c`, `mupdf/source/html/mobi.c` and `ext/gumbo-parser/gumbo.c` retain local depth, record and teardown bounds.
- `src/EngineMupdf.cpp` sets publisher and user CSS per document before layout. `src/libmupdf.def` exports the used MuPDF entry points for the installer variant.
- `premake5.lua` and `premake5.files.lua` describe the updated engine sources and dependency inputs. Under both `vs2022/` and `vs2026/` the matching files are `MakeLZSA.vcxproj`, `MakeLZSA.vcxproj.filters`, `libdjvu.vcxproj`, `libmupdf.vcxproj`, `libwebp.vcxproj`, `libwebp.vcxproj.filters`, `mupdf-libs.vcxproj`, `mupdf-libs.vcxproj.filters`, `mupdf.vcxproj`, `mupdf.vcxproj.filters`, `utils.vcxproj` and `zlib.vcxproj`.
- `ext/zlib/zlib.c` clears the deflate section's `GZIP` feature macro before the gz-file section reuses the name for a mode value. `src/SiporaNotices.inc` points to the refreshed embedded notices.
