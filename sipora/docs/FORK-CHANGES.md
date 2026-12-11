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
- `src/HomePage.cpp` routes About links to local topics. `src/SumatraStartup.cpp` and `src/Installer.cpp` route DLL, installer and administrator help locally.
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
