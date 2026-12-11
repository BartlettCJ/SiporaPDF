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
| src/Installer.cpp | Use owned installation paths, a restricted payload and scope-specific shortcuts. |
| src/Installer.h | Declare the scoped setup and ownership APIs. |
| src/InstallerCommon.cpp | Enforce directory ownership and allocate unique setup staging paths. |
| src/Menu.cpp | Remove dormant service menu items. |
| src/RegistryInstaller.cpp | Register additive, namespaced file associations and Windows Apps metadata. |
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
| src/tools/test_util.cpp | Check directory-path validation, names and version formatting. |
| src/utils/Log.cpp | Namespace and disable the developer pipe by default. |
| vs2022/SumatraPDF-dll.vcxproj | Build the branded installer with the MuPDF DLL payload. |
| vs2022/SumatraPDF.sln | Remove the release viewers' shell-extension build dependencies. |
| vs2022/SumatraPDF.vcxproj | Stamp the portable product executable. |
