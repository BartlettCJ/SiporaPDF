# SiporaPDF changes to upstream files

## Offline manual

- `docs/md/` contains the adapted upstream text and screenshots. `docs/md/index.md` supplies the shared navigation and `docs/md/About-this-manual.md` records attribution and licensing.
- `docs/manual.dat` is regenerated with `sipora/tools/build_manual.py` and checked in for the existing resource build. `cmd/gen-docs.ts` and `cmd/gen-docs-website.ts` both invoke that pipeline. The upstream Notion stylesheet and favicon are replaced by local assets under `docs/md/assets/`.
- `src/SumatraPDF.cpp` and `src/SumatraPDF.h` expose local topic routing and extract the embedded manual into a profile-specific, content-keyed directory. The existing viewer resource format is unchanged.
- `src/Menu.cpp` and `src/CommandPalette.cpp` list the local Help commands. The retired website commands still resolve locally when invoked through an older shortcut or command ID.
- `src/HomePage.cpp` routes About links to local topics. `src/SumatraStartup.cpp` and `src/Installer.cpp` route DLL, installer and administrator help locally.
- `src/Settings.h` and its generator, `cmd/gen-settings.ts`, point readers of the settings file to the local Advanced options reference.
