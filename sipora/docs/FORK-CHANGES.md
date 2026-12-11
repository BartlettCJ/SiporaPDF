# SiporaPDF changes to upstream files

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
| src/SumatraPDF.h | Route the project website command to SiporaPDF. |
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
