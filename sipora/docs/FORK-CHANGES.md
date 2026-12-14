# SiporaPDF changes to upstream files

## Page cache, warm-up and presentation tracking

- `src/RenderCache.cpp` and `src/RenderCache.h` manage bitmap and memory budgets, prioritize visible render requests, prefetch spreads, track completed tiles and reclaim cached pages during idle periods or memory pressure.
- `src/DisplayModel.cpp` and `src/DisplayModel.h` schedule warm-up when the active view is ready, track viewport changes, and record visible presentation and missed pages.
- `src/Canvas.cpp`, `src/Canvas.h` and `src/MainWindow.cpp` connect the cache to painting and timed maintenance, rank document windows by exposure and recency, and update the toolbar. `src/MainWindow.h` carries the per-window state.
- `src/EngineBase.cpp`, `src/EngineBase.h` and `src/EngineEbook.cpp` publish synchronized abort cookies for render jobs. The base render arguments also carry timing and text output.
- `src/EngineMupdf.cpp` and `src/EngineMupdf.h` reuse PDF page contents during raster and text preparation, publish tile layout information and record timing. `src/TextSelection.cpp` and `src/TextSelection.h` accept the resulting text into the selection cache.
- `src/Toolbar.cpp` and `src/Toolbar.h` draw the document cache map, current viewport and missed-page control. `src/SumatraPDF.cpp` dispatches their commands, and `src/SumatraDialogs.cpp` exposes the recovery timers.
- `src/Accelerators.cpp` binds Ctrl+Shift+M to missed-page review. `src/Menu.cpp`, `src/Menu.h`, `src/Commands.cpp`, `src/Commands.h` and `src/CommandPalette.cpp` expose the cache, review and scale controls.
- `cmd/gen-settings.ts`, `src/Settings.h` and `src/AppSettings.cpp` define and load cache, warm-up, retention, review, tracing and UI-scale settings, and migrate the former default idle time.
- `src/utils/WinUtil.cpp` and `src/utils/WinUtil.h` return the double-buffer blit result so presentation tracking can confirm the canvas paint. `src/SumatraUnitTests.cpp` covers presentation and retention decisions.

## UI scale and branding

- `src/Caption.cpp` draws the app icon in the caption at `DpiScale(16)` (the window's monitor and the UI scale), loaded with `LoadIconWithScaleDown`, instead of the class small icon at the primary monitor's size.
- `src/utils/Dpi.cpp` and `src/utils/Dpi.h` provide per-monitor automatic and fixed UI scaling. `src/AppSettings.cpp` and `src/AppSettings.h` scale application, menu and tree fonts for the window's monitor.
- `src/Tabs.cpp`, `src/Favorites.cpp` and `src/TableOfContents.cpp` use the window-aware fonts for tabs and navigation trees.
- `src/SumatraConfig.h` identifies SiporaPDF to the Windows taskbar. `src/SumatraPDF.rc` and `src/resource.h` wire up branded icons and resources, and `src/HomePage.cpp` draws the About header.
- `premake5.files.lua`, `vs2022/SumatraPDF.vcxproj`, `vs2022/SumatraPDF-dll.vcxproj`, `vs2026/SumatraPDF.vcxproj` and `vs2026/SumatraPDF-dll.vcxproj` include local tracing sources. `vs2022/SumatraPDF.vcxproj.filters`, `vs2022/SumatraPDF-dll.vcxproj.filters`, `vs2026/SumatraPDF.vcxproj.filters` and `vs2026/SumatraPDF-dll.vcxproj.filters` organize the added sources.

## Local-only services and start page

- Start-page thumbnails, which SiporaPDF first removed, are created again under a setting; see "Start page
  thumbnails".
- `src/UpdateCheck.cpp` and `src/UpdateCheck.h` remove the updater. `src/utils/HttpUtil.cpp` stubs in-process HTTP while explicit browser actions still use the shell.
- `src/SumatraStartup.cpp`, `src/SumatraPDF.cpp`, `src/CrashHandler.cpp` and `src/CrashHandler.h` drop remote update and crash-reporting routes. Optional performance traces stay in the application profile.
- `.github/workflows/build.yml`, `.github/workflows/codeql.yml` and `.github/workflows/daily.yml` are removed in favor of local release builds and checks.
- `.github/ISSUE_TEMPLATE/bug_report.md` asks for the SiporaPDF version and reproduction details. `readme.md` and `SECURITY.md` describe SiporaPDF's distribution, upstream attribution and reporting channels.

## HEIF and AVIF decoding

- `ext/heicdec` and `ext/dav1d` take the decoder amalgamation and dav1d 1.5.5 from SumatraPDF master. `ext/libheif` is removed and `ext/versions.txt` records the replacement.
- `src/utils/AvifReader.cpp`, `src/utils/AvifReader.h` and `src/utils/GdiPlusUtil.cpp` probe and decode the primary image with heicdec and pass the BGRA pixels, including alpha, to GDI+.
- `src/utils/GuessFileType.cpp` recognizes HEIF and AVIF major and compatible brands within the bounded `ftyp` box. It and `src/SumatraPDF.cpp` include the `.heif` extension in filename detection and the Open dialog.
- `premake5.lua`, `premake5.files.lua` and `cmd/build-with-mingw.ts` build heicdec and the updated dav1d. The VS 2022 and VS 2026 solutions and projects for `libmupdf`, `mupdf-libs`, `utils`, `SumatraPDF` and the codec libraries mirror the change. `src/libmupdf.def` exports the heicdec API used by the DLL-linked viewer.
- `src/SiporaNotices.inc`, `sipora/THIRD-PARTY-NOTICES.md` and `sipora/licenses/` record the heicdec and dav1d notices.

## About banner

- `src/HomePage.cpp` draws the About banner (`gfx/SiporaPDF-about.png`, or `gfx/SiporaPDF-about-hidpi.png` at high
  DPI) above the version. In high-contrast mode, or if the image cannot be drawn, it shows the application name and
  tagline as text.
- `src/SumatraPDF.rc` and `src/resource.h` add the two banner images as RCDATA resources.
- The installer and uninstaller window uses the same banner across the top of an ivory page, with the version under
  it and the status message in the brand's ink colour, in place of SumatraPDF's yellow page and coloured letters. The
  drawing is in `src/SiporaInstallerArt.h`. `src/InstallerCommon.cpp` calls it from its paint routine and disables the
  letter layout and reveal animation with `#if 0`; `src/Installer.cpp` and `src/Uninstaller.cpp` take the background
  and text colours of their option controls from it. High-contrast mode uses system colours and the name as text.

## First window

- `src/AppTools.cpp` (`GetDefaultWindowPos`) sizes the first window, used before any position is saved, to half the
  width and height of the monitor under the mouse pointer, centred in its work area, instead of a full-height window
  at Letter-page proportions.

## Interface fonts

- `src/HomePage.h` and `src/HomePage.cpp` draw the About and Properties windows in Segoe UI (labels) and Segoe UI
  Semibold (values and headings) instead of Arial and Arial Black, and the start page in Segoe UI instead of
  MS Shell Dlg, to match the menus, toolbar and sidebar. The About build row shows the 10-character revision.
- `src/Canvas.cpp` draws the loading and error messages in Segoe UI instead of MS Shell Dlg.
- `src/utils/WinUtil.cpp` (`CreateSimpleFont`) sizes fonts with `DpiScale()`, by the DPI of the window the DC belongs
  to and the UI scale, instead of the system DPI, so About, Properties and start page text matches the layout on
  every monitor.
- `src/SumatraProperties.cpp` creates the Properties window on its parent's monitor and, like About, stays fitted to
  its content when it moves to a monitor with a different scale.
- `src/HomePage.cpp` keeps the About window fitted to its content when it moves to a monitor with a different scale.
  Outside a drag it fits itself on `WM_DPICHANGED`. During a drag Windows' move loop keeps the size it chose, so the
  window answers `WM_GETDPISCALEDSIZE` with its content laid out at the new scale, takes the suggested rectangle, and
  fits itself again on `WM_EXITSIZEMOVE`.
- `src/utils/Dpi.cpp` and `Dpi.h` add `ScopedDpiOverride`, which makes `DpiGet()`, `GetUltraDpiScale()` and
  `DpiScale()` report the scale a window is about to have so it can lay out its content for it, and
  `DpiWindowSizeForClient()`. The UI scale rule itself is unchanged.
- `src/wingui/TreeView.cpp` and `src/wingui/WinGui.h`: `TreeView::SetFont` sends `WM_SETFONT`, and
  `TreeView::WndProc` passes it on to the tree control after recording it. `Wnd::WndProcDefault` only records the
  font, so before this the Bookmarks and Favorites trees kept the font they were created with when the window moved
  to a monitor with a different scale.
- `src/utils/WinUtil.cpp` and `WinUtil.h` add `GetFontVariant()`, a cached bold and/or italic copy of a font.
  `src/AppSettings.cpp` and `AppSettings.h` add `GetAppSidebarLabelFont()`, the interface font in bold at a window's
  scale, which `src/TableOfContents.cpp` (`CreateToc`), `src/Favorites.cpp` (`CreateFavorites`) and
  `RefreshUltraChrome` in `src/SumatraPDF.cpp` use for the Bookmarks and Favorites headings instead of the system
  bold font at creation and the regular interface font after a scale change.

## Settings names

- `cmd/gen-settings.ts` and `src/Settings.h` declare the current on-disk names and aliases for eleven settings.
- `src/utils/SettingsUtil.h` and `src/utils/SettingsUtil.cpp` read the legacy scalar aliases and remove them from the next save.
- `src/UpdateCheck.h` uses the current product name in the updater comment.
- `docs/md/Idle-recovery.md`, `docs/md/Missed-pages.md`, `docs/md/Page-cache.md` and `docs/md/UI-scale.md` show the current settings names.

## Interface translations

- `src/Installer.cpp` and `src/Uninstaller.cpp` mark the installer's and uninstaller's own messages, window titles
  and the Uninstall button for translation with `_TRA`, and `_TRN` where a message is passed on before display. The
  wording is unchanged. Usage text and the invalid-payload message stay in English, as upstream's do.
- `translations/translations-good.txt` and `translations/translations.txt` add the fork's strings in all 72 languages,
  carry the translations of strings renamed from SumatraPDF to SiporaPDF over to the new keys, and correct five
  existing translations that still named SumatraPDF (Macedonian and Polish "&About", three Hebrew installer
  messages). Upstream's entries for the old SumatraPDF keys are kept, so later upstream merges stay simple.
- The Kindle messages for DRM-protected books and reflowable Kindle Create files have translation entries; the
  source strings in `src/SiporaKf8Epub.cpp` and `src/SiporaKpf.cpp` are marked separately.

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

## Kindle KF8 books and Kindle Create files

- New files: `src/SiporaKf8Index.*` (index, fragment, URL and markup parsing), `src/SiporaKf8.*` (KF8 reader that rebuilds the book as EPUB entries), `src/SiporaKf8Epub.cpp` (MuPDF archive and engine opener), `src/SiporaKpf.cpp` (Kindle Create print replica reader) and `src/SiporaOpenError.*` (a per-file reason shown when a document cannot be opened).
- `src/EngineCreate.cpp` tries the KF8 reader before the MOBI reader for MOBI-kind files and falls back to the MOBI reader when it returns no engine, except for DRM-protected books. It opens `.kpf` files with the print replica reader.
- `src/EngineMupdf.cpp` and `src/EngineMupdf.h` add `LoadWithOpener`, which opens a document from a stream and an optional archive supplied by a callback, and reuse it when cloning. `LoadFromStream` accepts that archive. `src/EngineAll.h` declares the two Kindle constructors.
- `src/MobiDoc.cpp` exposes its PalmDOC and HUFF/CDIC record decoding to the KF8 reader through `MobiTextDecoder`, declared in `src/SiporaKf8.h`.
- `src/utils/GuessFileType.cpp` and `src/utils/GuessFileType.h` add the `.kpf` kind and recognize Kindle Create packages by their manifest; a manifest larger than 1 MiB is not inflated to check.
- `src/SumatraPDF.cpp` adds `.kpf` to the Open dialog, labels KF8 books "Mobi documents" in the Save As dialog, and appends the recorded reason to the load-error notification. `src/RegistryInstaller.cpp` adds `.kpf` to the Open with list.
- `src/libmupdf.def` exports `fz_open_document_with_stream_and_dir` and `fz_new_archive_of_size` for the DLL-backed viewer.
- `src/tools/test_util.cpp` tests the KF8 parsing helpers.
- `premake5.files.lua`, `cmd/build-with-mingw.ts` and the `vs2022` and `vs2026` project and filter files for `SumatraPDF`, `SumatraPDF-dll` and `test_util` include the new files.
- `sipora/tools/kf8_test.py` builds synthetic test books with kindlegen and checks them in the viewer, and writes crafted files that check the readers' work and memory limits.
- `CHANGELOG.md`, `docs/md/Supported-document-formats.md` and `docs/manual.dat` describe the support.

## Closing windows and saving settings

- `src/SumatraPDF.cpp` ports upstream `3ec6c7ea45` (`CloseWindow` is not re-entered from `WM_DESTROY`, #5418):
  `CloseWindow` saves before closing the last window and after closing any other, and removes a closed window from
  the window list before destroying it. `WM_DESTROY` no longer turns settings saving off for the rest of the run. It
  takes the follow-ups from upstream master that touch the same code: `WM_DESTROY` still closes a window destroyed by
  its host (`838c1bf222`), `CloseWindow` returns if hiding the window freed it (`dd58c82eb1`), the save after closing
  a non-last window runs on that early return too (the `CloseWindow` part of `e68eff4fa5`), and Exit and
  `WM_ENDSESSION` leave saving on when a window stays open or the session end is cancelled (`02e9b7036e`). Saving
  stays off once the last window has closed and the quit message is posted.

## Settings menu and the extended cache switch

- `src/Menu.cpp` removes the extended render cache and performance diagnostics toggles from the Settings menu and
  moves missed-page review to the end of the Go To menu, where it is disabled without a document. `src/Commands.h`
  drops the two toggle command IDs and `src/SumatraPDF.cpp` their handlers.
- `src/SiporaCacheSwitch.h` (new) holds the cache's run state: off when `PageCacheEnabled` is false at start, and set
  for the current run only by the Options dialog, where a changed checkbox also sets `PageCacheEnabled` back to true.
  `src/AppSettings.cpp` initializes it on the first settings load, applies a changed `PageCacheEnabled` from a
  reloaded settings file, and applies a change to open documents. `src/Canvas.cpp`, `src/DisplayModel.cpp`,
  `src/RenderCache.cpp`, `src/Toolbar.cpp` and `src/SumatraStartup.cpp` read the run state instead of the setting.
- `src/SumatraPDF.rc`, `src/resource.h` and `src/SumatraDialogs.cpp` add the Options checkbox, and
  `src/SumatraPDF.cpp` applies its change after the dialog closes.
- `premake5.files.lua` lists the new header. `src/tools/test_util.cpp` tests the switch rules.
- `translations/translations-good.txt` and `translations/translations.txt` add the checkbox label in all 72
  languages. `docs/md/Page-cache.md`, `docs/md/Page-cache-map.md`, `docs/md/Missed-pages.md`,
  `docs/md/Advanced-options-settings.md` and `docs/manual.dat` describe the new places.

## Start page thumbnails

- `src/SumatraPDF.cpp` has upstream's thumbnail creation again (`ShouldSaveThumbnail`, `CreateThumbnailForFile` and
  their calls in `ReloadDocument` and `LoadDocumentFinish`), skipped while `SaveThumbnails` is off. A thumbnail that
  finishes rendering after the setting was turned off is discarded.
- `cmd/gen-settings.ts` and `src/Settings.h` add `SaveThumbnails` (default true).
- `src/SiporaHomeThumbnails.cpp` and `src/SiporaHomeThumbnails.h` (new) lay out and draw the start page's
  "Save thumbnails" tick box and "Clear thumbnails" button, draw the tile shown for a document without a thumbnail,
  and delete the stored thumbnails. `src/HomePage.cpp` places the controls at the right end of the header row, or on a
  row of their own under it when the header row has no room, shows thumbnails only while `SaveThumbnails` is on and
  draws the tile otherwise. `src/CanvasAboutUI.cpp` handles the two
  controls' clicks.
- `src/SumatraPDF.rc`, `src/resource.h` and `src/SumatraDialogs.cpp` add "Save thumbnails" to the Options dialog,
  disabled while "Remember opened files" is off.
- `premake5.files.lua`, `cmd/build-with-mingw.ts` and the `vs2022` and `vs2026` project and filter files for
  `SumatraPDF` and `SumatraPDF-dll` include the new files.
- `translations/translations-good.txt` and `translations/translations.txt` add the three new strings in all 72
  languages. `docs/md/Privacy.md`, `docs/md/How-we-store-settings.md`, `docs/md/Advanced-options-settings.md` and
  `docs/manual.dat` describe the thumbnails and how to turn them off and clear them.

## Opening files from the clipboard

- `src/Commands.h` adds the internal command `CmdSiporaPasteOpen`, and `src/Accelerators.cpp` binds `Ctrl+V` and
  `Shift+Insert` to it. The command is left out of the accelerator table used while an edit control has focus, so
  edit boxes keep their own paste, and is kept in the tree view table. `src/SumatraPDF.cpp` handles the command.
- `src/Canvas.cpp` splits `OnDropFiles` into `GetDropFilesResolved` and `OpenDroppedFiles`, both now exported in
  `src/Canvas.h`, so pasted files open the same way as dropped files. Dropping is unchanged.
- `src/SiporaPasteOpen.cpp` and `src/SiporaPasteOpen.h` (new) read the clipboard: files copied in File Explorer
  (`CF_HDROP`), or text whose every non-blank line is an absolute path or `file:` URL of an existing file, at most
  20 lines, parsed by `src/SiporaPastePaths.cpp` and `src/SiporaPastePaths.h` (new). Otherwise a notification
  says there is nothing to open.
- `premake5.files.lua`, `cmd/build-with-mingw.ts` and the `vs2022` and `vs2026` project and filter files for
  `SumatraPDF` and `SumatraPDF-dll` include the new files; the `test_util` project files and its `premake5` list
  include `SiporaPastePaths`. `src/tools/test_util.cpp` tests the parsing.
- `translations/translations-good.txt` and `translations/translations.txt` add the notification in all 72
  languages. `docs/md/Keyboard-shortcuts.md`, `docs/md/Supported-document-formats.md` and `docs/manual.dat`
  describe the shortcut.

## Two facing pages in presentation mode

- `src/SiporaPresentationLayout.h` (new, header only, listed in `premake5.files.lua`) maps a layout to the one
  presentation mode uses: its non-continuous form (one page, two facing pages or book view).
- `src/DisplayModel.cpp`: `SetInPresentation` starts the presentation in that form instead of always one page.
  `SetDisplayMode` ignores any other layout while presenting, so no route (the `c` key, the command palette, the
  zoom-and-layout commands, DDE `SetView`) makes a presentation continuous. Leaving restores the earlier layout and
  zoom as before, and `GetDisplayState` still saves the earlier ones.
- `src/SumatraPDF.cpp`: `OnFrameKeyB` keeps `b` as "black screen" in presentation mode when two pages are shown,
  instead of flipping a page.
- `src/SumatraStartup.cpp`: `-view` is applied before `-presentation` enters presentation mode, so the presentation
  starts from that view and leaving it returns to it.
- `src/tools/test_util.cpp` tests the layout mapping. `docs/md/Scrolling-and-zooming.md`,
  `docs/md/Keyboard-shortcuts.md`, `docs/md/Command-line-arguments.md` and `docs/manual.dat` describe the behaviour.

## Sidebar width across monitors and UI scales

- `src/SiporaSidebarWidth.h` (new, header only, listed in `premake5.files.lua`) converts sidebar widths between a
  window's pixels and the saved unit, pixels at 96 DPI and 100% UI scale, and scales a width when the window's DPI
  or UI scale changes.
- `src/SumatraPDF.cpp`: `RememberDefaultWindowPosition` saves `SidebarDx` in that unit and sets
  `SidebarDxAt96Dpi`. `RefreshUltraChrome`, which runs on `WM_DPICHANGED` and `WM_MOVE`, scales the ToC box by the
  change in DPI times UI scale before the frame is laid out again, then saves the new width. `WM_GETMINMAXINFO`
  converts the saved width to the window's pixels. At run time widths, the splitter, the minimum (150 px) and the
  maximum (half the client width) stay in the window's pixels.
- `src/SumatraPDF.h` declares `SidebarDxForNewWindow`, which `src/TableOfContents.cpp` (`CreateToc`) and
  `src/Favorites.cpp` (`CreateFavorites`) use for the initial width instead of the raw `SidebarDx`.
- `cmd/gen-settings.ts` and `src/Settings.h` add `SidebarDxAt96Dpi` after `SidebarDx` and describe the unit. A file
  without it holds `SidebarDx` in screen pixels; that value is applied unchanged once and saved in the new unit.
  The `SidebarDx` copies in `FileStates` and `SessionData` mirror the global value and are not read.
- `src/tools/test_util.cpp` tests the conversions. `docs/md/Advanced-options-settings.md` and `docs/manual.dat`
  document the setting.

## Saving the reading state while reading

- `src/SumatraPDF.cpp`: `ReadingStateChanged` and `ScheduleSaveReadingState` restart one thread timer (3 s); when it
  fires, `SaveReadingStateNow` calls `SaveSettings`, which writes only if the text changed. The timer is restarted
  from the page-change and zoom callbacks, `SwitchToDisplayMode`, rotation (keys and commands, and the rotate gesture
  in `src/Canvas.cpp`), `LoadModelIntoTab` (tab selection), a session-restored or reloaded document finishing its
  load, and `ReloadDocument`. `WM_ACTIVATEAPP` with `wParam` FALSE saves at once. Nothing is saved once
  `gDontSaveSettings` is set; during startup (session restore) or while a window is being closed the save is
  postponed by another 3 s.
- `src/AppSettings.cpp`/`.h`: `gReloadingSettings` is set while `ReloadSettings` runs, and no save is scheduled
  during it, so two processes sharing a settings file do not rewrite it for each other.
- Documents open in several views: `src/WindowTab.h` adds an in-memory `useStamp`, set from one counter when a view
  is navigated, zoomed, re-laid out, rotated, selected, opened or duplicated (not when it is activated, restored at
  startup or reloaded). `src/SiporaReadingState.h` (new, header only, listed in `premake5.files.lua`) keeps the
  stamp of the view that last wrote each `FileState`; `UpdateTabFileDisplayStateForTab` skips a view with an older
  stamp, and a view not used since startup does not overwrite a document that is also open elsewhere. `CloseWindow`
  writes the `FileState`s of a window that is not the last one before closing it. `src/Tabs.cpp` keeps the stamp
  when a tab moves to a new window. `SessionData` is unchanged.
- `src/tools/test_util.cpp` tests the last-writer rule.

## Start page: last-view pictures, copies and Reopen previous location

- `src/SiporaLastView.cpp` and `src/SiporaLastView.h` (new) keep a picture of each view as it was last drawn and save
  it as `<thumbnail name>-v<copy>.png` beside the thumbnails, only while thumbnails are saved. The picture is a scaled
  copy of the canvas back buffer, taken only when that buffer holds the finished drawing of the view's document, so
  closing renders nothing; without one the previous picture stays. They also keep a document's copies (below), open
  a start-page tile at its copy's place, and delete pictures with their thumbnails or history entries.
- `src/MainWindow.h`/`.cpp` and `src/Canvas.cpp`: `DrawDocument` reports whether the drawing is complete, and the
  window records which document its back buffer shows (`bufferCtrl`, `bufferComplete`), reset when the canvas is
  resized, shows the start page or loses its document.
- `src/WindowTab.h`/`.cpp`: a tab holds its picture (`lastView`) until it closes, and the copy it shows (`copyId`).
  `src/Tabs.cpp` takes the picture when the tab goes to the background, and a tab moved to a new window keeps its
  copy and place. `src/SumatraPDF.cpp` takes and saves it when a tab or window closes, on exit and when a document
  replaces another in the same tab.
- Copies: `src/SiporaDocCopies.h` (new, header only, listed in `premake5.files.lua`) holds the pure bookkeeping.
  `cmd/gen-settings.ts` and `src/Settings.h` add `FileStates -> Copies` (an array of `DocCopy`: id and place, the
  most recently read first, at most 4) and `SessionData -> TabStates -> CopyId`, plus the in-memory
  `FileState::placeRecorded` and `DocCopy::lastUse`. `src/GlobalPrefs.cpp`/`.h` add `NewDocCopy`/`DeleteDocCopy`.
  `src/utils/SettingsUtil.cpp`/`.h` add `FieldInfo::omitEmpty`, so an empty `Copies` is not written and a document
  with one view is saved exactly as before. Regenerating `Settings.h` from `gen-settings.ts` would number the two
  `PointF` metadata tables the other way round; the result is equivalent.
- `src/SumatraPDF.cpp`: `UpdateTabFileDisplayStateForTab` records a view's place in its copy when the document has
  copies or is open in another view, and marks the place as recorded. `ReplaceDocumentInCurrentTab` opens at a
  copy's place when asked, or at the remembered place for Reopen previous location even when
  `RememberStatePerDocument` is off or `UseDefaultState` is set. `LoadDocumentFinish` links the new tab to a copy and
  records the place of a document replaced in a reused tab. `CloseWindow` records the places of all its tabs, also
  when closing without saving the settings. `src/SumatraPDF.h` adds the load arguments. `src/SumatraStartup.cpp` and
  `src/AppSettings.cpp` keep each session tab's copy; `RememberSessionState` takes a not yet loaded tab's state from
  that tab rather than from the first matching one. `LoadSettings` drops invalid `Copies` entries.
- `src/HomePage.cpp` lays out one tile per copy and, for the document under the pointer, draws its pictures in place
  of the thumbnails; `src/SiporaHomeThumbnails.cpp`/`.h` fit and draw them. `src/CanvasAboutUI.cpp` tracks the
  pointer (`WM_MOUSEMOVE`, `WM_MOUSELEAVE`) and opens a tile's copy on click. `src/MainWindow.h` adds the
  tile's copy to `StaticLink` and the hovered document to the window.
- `src/Menu.cpp` adds "Reopen previous location" to the tile menu (`CmdSiporaReopenPreviousLocation` in
  `src/Commands.h`), greyed out without a known place, and makes "Remove From History" on one of several copies
  remove only that copy.
- `premake5.files.lua`, `cmd/build-with-mingw.ts` and the `vs2022` and `vs2026` project and filter files for
  `SumatraPDF` and `SumatraPDF-dll` include the new files. `src/tools/test_util.cpp` tests the copy bookkeeping and
  the settings round trip.
- `translations/translations-good.txt` and `translations/translations.txt` add the menu item in all 72 languages.
  `CHANGELOG.md`, `docs/md/Privacy.md`, `docs/md/How-we-store-settings.md`,
  `docs/md/Advanced-options-settings.md` and `docs/manual.dat` describe the pictures, copies and settings.

## Start page: groups, dragging, layout and history controls

- `src/SiporaHomeOrder.h` (new, header only) holds the pure rules: the order of the tiles (pinned, then up to
  `kHomeFrequentMaxDocs` documents scoring at least `kHomeFrequentMinScore` on the weekly-halving `OpenCount`, then
  the rest newest first, with a hand-set `TileOrder` kept within each group), where a dragged tile lands and whether
  the drop pins it, and the grid (up to five centred columns, widening when the rows reach the bottom, then hiding
  the oldest tiles). `HomeHistoryCap()` is 1.5 times the tiles that fit on a 7680x4320 screen at 100%.
- `src/SiporaHomePage.cpp` and `src/SiporaHomePage.h` (new) collect the tiles from the history (one per copy;
  only pinned tiles while `RememberOpenedFiles` is off), sort automatically, pin a single tile, and run a tile drag
  (pointer capture, drop slot, drop, cancel on Esc or lost capture).
- `src/HomePage.cpp`: the start page section lays out the grid from `SiporaHomeOrder.h`, draws the drag placeholder
  and the dragged tile last at the pointer, and gives each tile its pinned or shadowed look. The start page no
  longer needs `RememberOpenedFiles`. `src/SiporaHomeThumbnails.cpp`/`.h` draw the shadow, pin mark and
  placeholder, lay out the **Save history** and **Clear history** controls beside the thumbnail ones (stacked when the
  window is narrow), and ask the Clear thumbnails and Clear history questions in a TaskDialog.
- `src/CanvasAboutUI.cpp` starts, follows and ends a tile drag from the mouse messages (`WM_LBUTTONDOWN`,
  `WM_MOUSEMOVE`, `WM_LBUTTONUP`, `WM_CAPTURECHANGED`), shows the move cursor while dragging, and handles the two new
  links. `src/MainWindow.h`/`.cpp` hold the window's drag state. `src/SumatraPDF.cpp` cancels a drag on Esc.
- `src/Menu.cpp` adds the menu of the start page's empty space with **Sort automatically**
  (`CmdSiporaSortAutomatically` in `src/Commands.h`), and **Pin Document** on a tile pins that tile only.
  `src/SumatraStartup.cpp` shows the start page also while `RememberOpenedFiles` is off.
- Settings: `cmd/gen-settings.ts` and `src/Settings.h` add `FileStates -> TileOrder` and
  `FileStates -> Copies -> IsPinned`/`TileOrder`, all written only when set. `src/utils/SettingsUtil.cpp`/`.h`
  extend `omitEmpty` to `false` booleans and `0` integers. `src/SiporaDocCopies.h` keeps a document's `IsPinned`
  in step with its copies' pins and pins all copies of a document pinned by an older version;
  `src/SiporaLastView.cpp`/`.h` carry the pins when copies are recorded or removed.
- `src/FileHistory.cpp`/`.h`: the history limit is `HomeHistoryCap()` documents not counting pinned ones (it was
  1000 in all), the missing-file check covers every entry the start page can show, and `ForgetRecentlyClosedDocument`
  drops a cleared document from the reopen list.
- `src/SumatraPDF.cpp`: documents go to the Windows recent list through `AddToShellRecentDocs`, which does nothing
  while `RememberOpenedFiles` is off; file dialogs then pass `OFN_DONTADDTORECENT`. For **Clear history**,
  `src/SiporaHomeThumbnails.cpp` removes its documents from the list through `IApplicationDestinations`. The Options
  dialog clears the history only when
  **Remember opened files** changes from on to off.
- `premake5.files.lua`, `cmd/build-with-mingw.ts` and the `vs2022` and `vs2026` project and filter files for
  `SumatraPDF` and `SumatraPDF-dll` include the new files. `src/tools/test_util.cpp` tests the order, drop, grid and
  cap rules and the settings round trip of the new fields.
- `translations/translations-good.txt` and `translations/translations.txt` add the eight new strings in all 72
  languages. `CHANGELOG.md`, `docs/md/Privacy.md`, `docs/md/Advanced-options-settings.md` and `docs/manual.dat`
  describe the behaviour and settings.

## Start page drawing speed

- `src/SiporaHomeThumbnails.cpp` draws each tile's shadow from a sprite rendered once per look (resting or lifted
  tile, theme colour, scale) and put together in nine pieces with `GdiAlphaBlend`, instead of filling one antialiased
  GDI+ layer per pixel of blur (13 for a resting tile at 192 dpi) for every tile at every paint;
  `src/SiporaHomeOrder.h` holds the sprite and piece geometry. The only upstream file touched is
  `src/tools/test_util.cpp`, which tests that geometry.

## Taskbar jump list tasks

- `src/SiporaJumpList.cpp` and `src/SiporaJumpList.h` (new) write the jump list with `ICustomDestinationList` for
  `kAppUserModelId`: Windows' Recent category (`AppendKnownCategory(KDC_RECENT)`) and two tasks, shortcuts to the
  executable with its icon and a `PKEY_Title`. **New window** has no arguments (a plain start asks a running
  instance for a new window through the `[NewWindow]` DDE command); **Open file...** passes `-open-dialog`. The list
  is written on a background thread, only by the installed copy (`HasBeenInstalled()`), and the newest request wins.
  `DeleteJumpList()` removes it. `src/SiporaJumpListTasks.h` (new, header only) holds the task arguments and
  `StripAccessKeyTemp()`, which turns the menu string `New &window` into the title.
- `src/SumatraStartup.cpp` writes the list before the message loop (not in plugin or stress-test mode), and with
  `-open-dialog` and no files shows the Open dialog before looking for a running instance, then continues with the
  chosen files as if they had been on the command line; cancelling exits with code 0. `src/Flags.cpp`, `src/Flags.h`
  and `cmd/gen-flags.ts` add `-open-dialog`.
- `src/SumatraPDF.cpp`: `PickFilesToOpen()` (declared in `src/SumatraPDF.h`) is the dialog part of `OpenFile()`, with
  an optional owner window; `SetCurrentLanguageAndRefreshUI()` rewrites the list so the titles follow the language.
  `src/Uninstaller.cpp` deletes the list after a successful uninstall.
- `premake5.files.lua`, `cmd/build-with-mingw.ts` and the `vs2022` and `vs2026` project and filter files for
  `SumatraPDF` and `SumatraPDF-dll` include the new files. `src/tools/test_util.cpp` tests the access-key stripping
  and that the task arguments parse to the intended switches.
- `translations/translations-good.txt` and `translations/translations.txt` add `Open file...` in all 72 languages.
  `CHANGELOG.md`, `docs/md/Command-line-arguments.md`, `docs/md/Supported-document-formats.md`,
  `docs/md/Uninstalling-SumatraPDF.md` and `docs/manual.dat` describe the entries and the switch.

## Starting outside another app's package

- `src/SiporaPackage.cpp` and `src/SiporaPackage.h` (new, Win32 and COM only) detect package identity
  (`GetCurrentPackageFullName`, loaded at run time) and redirected AppData writes (a hidden delete-on-close file
  whose final path, from `GetFinalPathNameByHandleW`, lies outside the folder it was created in). Some packaged apps
  start processes without package identity whose writes are still redirected, so both are checked. They start the
  viewer again through the desktop shell (`IShellWindows::FindWindowSW(SWC_DESKTOP)`, the desktop view's
  `IShellFolderViewDual`, `IShellDispatch2::ShellExecute`), after `AllowSetForegroundWindow` for the shell's process,
  and run a hand-off through named kernel objects keyed on the original process id: the new process takes over or
  declines; the original waits for that answer (15 s), then for the new process to finish handling its command line
  (at most 2 min).
- `src/SiporaPackageRestart.cpp` and `src/SiporaPackageRestart.h` (new) decide which command lines restart, rebuild
  the parameters (the hidden switch, then the original arguments exactly as they were), and run the startup step.
  Printing, `-exit-when-done`, `-dde`, plugin mode, the stress test, developer and installer modes, and an
  `-appdata` folder outside the user's AppData folders carry on in place, as do an executable or working directory
  that exists only in the package's private store. A restarted viewer declines when a file named on its command line
  is missing, and the original then opens it in place.
- `src/Flags.cpp`, `src/Flags.h` and `cmd/gen-flags.ts` add the internal switch `-package-restarted <pid>`, which
  also keeps a restarted viewer from restarting again. `src/SumatraStartup.cpp` runs the startup step before the log and the settings, and
  ends the hand-off before the message loop and on exit.
- `premake5.files.lua`, `cmd/build-with-mingw.ts` and the `vs2022` and `vs2026` project and filter files for
  `SumatraPDF`, `SumatraPDF-dll` and `test_util` include the new files. `src/tools/test_util.cpp` tests the argument
  rebuilding (spaces, Unicode, quotes, many files, every switch) and the restart decision.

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
- `src/Annotation.cpp` checks an annotation against its engine's page list before deletion. `src/Selection.cpp` skips page references made stale by a reload.
- `src/EngineDjVu.cpp` serializes shared context lifetime and resolves named links. `src/ChmModel.cpp` owns and tears down the HTML view and callback together.
- `src/Translations.cpp` handles an empty translation resource. `translations/translations-good.txt` and `translations/translations.txt` include the upstream maintenance translations.

## Setup and Windows launch

- `src/MuPDF_Exports.cpp` uses MuPDF's current infinite rectangle bounds for the DLL-backed viewer's first-page display-list replay.
- `src/utils/LzmaSimpleArchive.cpp` validates member paths before extraction and publishes entries only after the archive passes validation. `src/tools/test_util.cpp` covers the Windows name rules.
- `src/Installer.h` and `src/InstallerCommon.cpp` define and create protected staging directories for temporary uninstall workers.
- `src/Uninstaller.cpp` launches the worker from protected staging, schedules its removal and preserves a retry path when an installed file is locked.
- `src/Installer.cpp` starts an interactive installation without a scope or folder on the command line as an install for all users, because Windows 11's Default apps page does not list per-user installations; an existing per-user installation keeps its scope (`SiporaDefaultInstallForAllUsers` in `src/SiporaInstall.h`, covered by `src/tools/test_util.cpp`). The options panel opens by itself only for `-all-users`, and a declined elevation prompt shows how to install for one user.
- `src/utils/WinUtil.cpp` quotes the executable path in the non-elevated launch fallback, and its Show in folder fallback runs `explorer.exe` from the Windows folder when that file exists (the check was inverted, so the fallback never ran). `src/ExternalViewers.cpp` resolves configured executable paths and quotes the document argument for viewer commands without a template.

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
- `src/Canvas.cpp` also handles overview scrolling and double-click, and suppresses frames and missed-page outlines in the grid.
- `src/SumatraPDF.cpp` dispatches the command, uses document scrollbars, and routes overview zoom and Page Up/Down.
- `src/SumatraUnitTests.cpp` exercises overview pairing, geometry, direction and zoom.
- `premake5.files.lua` includes the overview sources in the application and utility tests.
- The viewer project and filter files include the new sources. `vs2022/test_util.vcxproj` and `vs2022/test_util.vcxproj.filters` include the overview and other local utility test inputs.

## Offline manual

- `docs/md/` adapts the upstream manual pages and screenshots for SiporaPDF, removes topics specific to retired services and tools, and adds SiporaPDF feature and privacy pages. `docs/md/index.md` supplies navigation and `docs/md/About-this-manual.md` credits the upstream manual.
- `docs/manual.dat` is regenerated with `sipora/tools/build_manual.py` and checked in for the existing resource build. `cmd/gen-docs.ts` and `cmd/gen-docs-website.ts` both invoke that pipeline. Local manual assets replace `docs/www/notion.css` and `docs/www/favicon.ico`.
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
| src/Installer.cpp | Use owned installation paths, a restricted payload and scope-specific shortcuts. Finalize setup logs before opening them in interactive mode. Use the SiporaPDF window colours. Default interactive installs to all users. |
| src/Installer.h | Declare the scoped setup and ownership APIs. |
| src/InstallerCommon.cpp | Enforce directory ownership and allocate unique setup staging paths. Draw the SiporaPDF artwork in place of the letter logo. |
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
| src/Uninstaller.cpp | Prove scope and ownership before narrow file and registration removal. Use the SiporaPDF window colours. |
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

`mupdf/` uses Artifex tag `1.28.7` (`7f219ad862f17bb33eb1f4f716a8c03c1b588d9e`) and the applicable patches from the SumatraPDF `550c2989fe1cfa3fbefc2c1cacaa39781a4b68e1` vendor tree. `ext/versions.txt` records the accompanying local library versions and revisions.

- `mupdf/source/html/css-apply.c`, `mupdf/source/html/html-parse.c`, `mupdf/source/html/html-layout.c`, and `mupdf/source/svg/svg-run.c` reconcile the Artifex 1.28.7 CSS, table, image and SVG edits with the Windows viewer's existing SumatraPDF patches. `mupdf/source/fitz/output-pdfocr.c` also retains the grayscale source-row advance from SumatraPDF.
- `mupdf/include/mupdf/fitz/context.h`, `mupdf/include/mupdf/fitz/display-list.h`, `mupdf/include/mupdf/pdf/crypt.h`, `mupdf/source/fitz/error.c`, `mupdf/source/fitz/image.c`, `mupdf/source/pdf/pdf-crypt.c` and `mupdf/source/tools/pdfinfo.c` omit hooks whose callers are specific to the newer SumatraPDF app.
- `mupdf/source/fitz/font-table.h` restores the embedded Noto fallback selection for the 3.6 Windows build. `mupdf/source/fitz/xml.c`, `mupdf/source/html/mobi.c` and `ext/gumbo-parser/gumbo.c` retain local depth, record and teardown bounds.
- `src/EngineMupdf.cpp` sets publisher and user CSS per document before layout. `src/libmupdf.def` exports the used MuPDF entry points for the installer variant.
- `premake5.lua` and `premake5.files.lua` describe the updated engine sources and dependency inputs.
- `vs2022/libmupdf.vcxproj` and `vs2026/libmupdf.vcxproj` link the refreshed MuPDF inputs for the installer DLL. `vs2022/mupdf.vcxproj`, `vs2022/mupdf.vcxproj.filters`, `vs2026/mupdf.vcxproj` and `vs2026/mupdf.vcxproj.filters` enumerate the renamed or added engine files for the static build.
- `vs2022/mupdf-libs.vcxproj`, `vs2022/mupdf-libs.vcxproj.filters`, `vs2026/mupdf-libs.vcxproj` and `vs2026/mupdf-libs.vcxproj.filters` track the refreshed amalgamations and JPEG library inputs.
- `vs2022/MakeLZSA.vcxproj`, `vs2022/MakeLZSA.vcxproj.filters`, `vs2026/MakeLZSA.vcxproj` and `vs2026/MakeLZSA.vcxproj.filters` build the zlib amalgamation in the archive utility.
- `vs2022/libdjvu.vcxproj` and `vs2026/libdjvu.vcxproj` use the refreshed JPEG header paths. `vs2022/zlib.vcxproj` and `vs2026/zlib.vcxproj` build the zlib amalgamation.
- `vs2022/libwebp.vcxproj`, `vs2022/libwebp.vcxproj.filters`, `vs2026/libwebp.vcxproj` and `vs2026/libwebp.vcxproj.filters` enumerate the current WebP snapshot. `vs2022/utils.vcxproj` and `vs2026/utils.vcxproj` use the updated codec headers.
- `vs2022/dav1d.vcxproj`, `vs2022/dav1d.vcxproj.filters`, `vs2026/dav1d.vcxproj` and `vs2026/dav1d.vcxproj.filters` build the new dav1d sources and assembly. `vs2022/libheif.vcxproj`, `vs2022/libheif.vcxproj.filters`, `vs2026/libheif.vcxproj` and `vs2026/libheif.vcxproj.filters` are deleted with libheif.
- `ext/zlib/zlib.c` clears the deflate section's `GZIP` feature macro before the gz-file section reuses the name for a mode value. `src/SiporaNotices.inc` points to the refreshed embedded notices.

### Replaced vendor trees

- `ext/brotli/` updates to Brotli 1.2.1.
- `ext/dav1d/` updates to dav1d 1.5.5.
- `ext/extract/` updates to the Artifex Extract snapshot listed in `ext/versions.txt`.
- `ext/freetype/` updates to FreeType 2.14.3.
- `ext/gumbo-parser/` replaces the split sources with the Artifex Gumbo amalgamation.
- `ext/harfbuzz/` updates to HarfBuzz 13.0.1.
- `ext/jbig2dec/` replaces the split sources with the jbig2dec 0.20 amalgamation.
- `ext/lcms2/` updates to the multithreaded Artifex Little CMS snapshot.
- `ext/libheif/` is removed in favor of heicdec and dav1d.
- `ext/libjpeg-turbo/` updates to libjpeg-turbo 3.2.1.
- `ext/libwebp/` updates to libwebp 1.6.0.
- `ext/mujs/` updates to the MuJS snapshot listed in `ext/versions.txt`.
- `ext/openjpeg/` updates to the Artifex OpenJPEG snapshot listed in `ext/versions.txt`.
- `ext/unrar/` is removed from the vendored libraries.
- `ext/zlib/` updates to the zlib 1.3.2 amalgamation.
- `ext/mupdf_load_system_font.c` carries the upstream guard for missing Windows font-face names.
