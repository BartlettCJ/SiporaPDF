# Changelog

SiporaPDF's version numbers have the form `vX.XXX`. Each build advances the number by 0.001, so released versions
can skip numbers. `SiporaPDF.exe -version` prints the version, the build revision, the SumatraPDF base and the MuPDF
version.

## SiporaPDF v1.053

Changes since the first public release, v1.031.

### Start page

- Thumbnails of recently opened documents are back on the start page, as in SumatraPDF. They are saved only in the
  settings folder. Untick **Save thumbnails** at the top of the start page, or in **Settings > Options...**, to stop
  saving and showing them (`SaveThumbnails`), and press **Clear thumbnails** to delete the saved ones.
- A document without a thumbnail shows its file type's icon on a plain tile instead of an empty frame.
- Pointing at a document on the start page shows what was on screen when you last closed it, at the zoom and
  scroll position you left it, both pages if two were shown, instead of its first page. The picture is kept with the
  thumbnails, from the view as it was already drawn, so closing is no slower; with **Save thumbnails** off none is
  made, and **Clear thumbnails** or **Remove From History** deletes it.
- A document that was open in more than one window at once gets a tile on the start page for each of those views,
  each with its own place and picture, up to four; pointing at one shows all of them. Clicking a tile opens that view
  where it was, and opening the file in the usual way goes to the one you read most recently. **Remove From History**
  on one of them removes only that one.
- The start page's menu for a document has **Reopen previous location**, which opens it where it was last read even
  when it would otherwise open with the default view (`UseDefaultState`, or `RememberStatePerDocument` off, for
  documents read since SiporaPDF started). It is greyed out when no place is known.
- The start page puts pinned documents first, then the ones you have opened most lately (at least three opens, with
  each week halving the count, five documents at most), then the rest, newest first. Pinned tiles lie flat with a pin
  mark in the corner; the others cast a shadow.
- Start page tiles can be dragged into any order. Dropping a tile next to a pinned one pins it, and dragging a pinned
  tile further into the unpinned ones unpins it; while you drag, the tile shows how it will land, flat with a pin mark
  or with a shadow. Once you have arranged the unpinned tiles, a new document joins at their front and a reopened one
  keeps its place. **Sort automatically**, on the menu of the page's empty space, goes back to the automatic order.
  Each view of a document that was open in several windows has its own tile, pin and place in the order, and they
  stay together unless you drag them apart.
- The start page fills the window: up to five columns, then wider when the rows reach the bottom, and the oldest
  documents are left out when it is full, without scrolling. The tiles grow with the UI scale. SiporaPDF now keeps up
  to 900 documents in its history besides the pinned ones, which are never dropped.
- **Save history** and **Clear history** sit at the top of the start page. **Save history** is **Remember opened
  files**: while it is off the start page shows only pinned documents, and opened documents are not added to Windows'
  recent items. **Clear history** removes the documents with their places, settings and pictures, and takes them off
  the taskbar's recent list; open documents stay open. When documents are pinned, it asks whether to clear those too,
  and **Clear thumbnails** asks the same about their thumbnails.
- The start page draws its tiles several times faster on large screens, so pointing at a document shows its
  picture straight away, where it could take up to a second on a 4K monitor, and a dragged tile keeps up with
  the pointer.

### Saving your place

- The reading state is saved while SiporaPDF is in use, not only when it closes: three seconds after the page, zoom,
  layout, rotation or current tab last changed, and at once when you switch to another program. A crash or power
  cut no longer loses your place, and a run of page turns is written once.
- A document open in several windows or tabs at different places reopens from the Recent list at the place you read
  in most recently. Closing the other window leaves that place alone, and closing the window you were reading in
  keeps its place even if the other window stays open. Each window and tab still comes back at its own place with
  the session.

### Kindle books

- Kindle KF8 books (`.azw3`, and the KF8 part of `.mobi` and `.azw` files that carry both formats) open with their
  own layout, styles, fonts, images, links and table of contents. Fixed-layout books, such as comics and picture
  books, show one page at a time, and text placed over their pictures can be selected and searched. Older MOBI books,
  and KF8 books that cannot be read this way, open as before.
- Kindle Create print replica files (`.kpf`) open as the PDF they contain. Reflowable Kindle Create books (KFX) are
  not supported yet, and SiporaPDF says so.
- Kindle books protected by DRM show a message saying so instead of a blank page.
- `.kpf` is in the Open dialog and in the installer's Open with list. The installer does not change which program
  opens these files by default.

### Opening documents

- Right-clicking SiporaPDF's taskbar button now offers **New window** and **Open file...** below the Recent list.
  New window opens another window with the start page (or starts SiporaPDF if it is not running). Open file... shows
  the Open dialog, and the chosen documents open as double-clicked ones do. The entries follow the interface
  language, appear only for the installed copy, and are removed by the uninstaller. Open file... uses the new
  `-open-dialog` command-line option, which can also be used on its own.
- `Ctrl + V` or `Shift + Insert` opens the files on the clipboard: files copied in File Explorer, or text that
  is nothing but full file paths or `file:` URLs, up to 20, one per line. They open as dropped files do. With
  anything else on the clipboard, a short message says there is nothing to open. In the Find and page boxes the
  keys still paste text.
- A document opened from an app that runs as a Windows (MSIX) package, as some Microsoft Store apps do, now opens
  in an ordinary SiporaPDF. Before, a SiporaPDF started that way ran inside the app's package and kept its settings, history and
  thumbnails in the app's private storage, so a SiporaPDF started any other way never saw them, and later opens from
  the same app read back old copies. SiporaPDF now starts itself again through File Explorer, outside the package,
  before it reads any settings. Printing from the command line, `-exit-when-done`, `-dde`, plugin mode and an `-appdata`
  folder outside AppData carry on as before, and a file that only the other app can see still opens.

### Presentation mode

- Presentation mode shows two facing pages when the document is in facing or book view (continuous or not), and
  one page otherwise. Page turning moves a whole spread, with the cover alone in book view and right-to-left order
  kept for manga. `Ctrl + 6`, `Ctrl + 7` and `Ctrl + 8` switch the layout while presenting; continuous view and the
  spread overview stay off. Leaving the presentation restores the earlier view and zoom, and `b` still blanks the
  screen. On the command line, `-view` sets the view that `-presentation` starts from.

### Installer

- A new look: the SiporaPDF banner on an ivory page in place of SumatraPDF's yellow page and coloured letters, in
  the installer and the uninstaller.
- The installer window now installs for all users by default, in `%ProgramFiles%\SiporaPDF`, and Windows asks for
  administrator permission. Windows 11 lists SiporaPDF under **Settings > Apps > Default apps** only for an
  installation for all users. To install for your Windows account only, open **Options** and untick **Install for
  all users**. An existing installation for your account only is updated where it is, and command-line installs are
  unchanged (`-all-users` selects all users).
- If you decline the administrator prompt, the installer says how to install for your account only.

### Languages

- All 72 interface languages are complete again. SiporaPDF's own additions are now translated: the page cache map
  and its states, missed-page review, the spread overview, the UI scale menu, the cache recovery timers, the
  installer's and uninstaller's messages, and the messages for DRM-protected and reflowable (KFX) Kindle books.
- Translations that named SumatraPDF, such as the installer's buttons and the uninstall prompt, now name SiporaPDF.

### Settings

- The extended render cache is now turned off in **Settings > Options...**: tick **Turn extended render cache off
  until next restart**. It comes back on when SiporaPDF next starts, or at once if you untick the box. To keep it off
  at every start, set `PageCacheEnabled = false` in the advanced settings; changing the box in Options sets it back
  to `true`. The **Extended render cache** item has left the Settings menu.
- **Local performance diagnostics** has left the Settings menu too. Performance traces are still available as the
  `PerformanceTraces` advanced setting.
- **Review missed pages** has moved from the Settings menu to the Go To menu. `Ctrl + Shift + M` still opens it.

### Fixes

- The Bookmarks and Favorites sidebar keeps its size when a window moves to a monitor with a different display
  scale, instead of keeping its width in pixels: a sidebar sized on a 4K monitor no longer comes up twice as wide on
  an HD one. The saved width (`SidebarDx`) is now independent of the monitor and the UI scale, so it fits whichever
  monitor the window opens on. A width saved by an earlier version is used as it is the first time, then saved in
  the new form.
- The Bookmarks and Favorites lists, and their headings, now change size with the monitor's display scale when a
  window moves between monitors. They used to keep the size they were created at, so bookmarks moved from an HD
  monitor to a 4K one came out half size, and twice the size going the other way.
- Settings are saved again for the rest of the run after a window is closed. Closing any SiporaPDF window,
  for example a second window, used to stop all saving until SiporaPDF was restarted, so recent files,
  reading positions and the open documents were lost when it ended.
- **Open Directory In Explorer**: when Windows cannot pass the file to the default file manager, SiporaPDF now falls
  back to opening Explorer with the file selected. SumatraPDF 3.6.1 had this check reversed, so nothing opened.
- The program icon at the left of the tab bar is sized for the monitor the window is on and for the UI scale, like
  the menu button beside it. It used to keep the main monitor's size, so it looked small on a 4K screen.

## First public release: SiporaPDF v1.031

This first release is based on SumatraPDF 3.6.1 and the fixes made since on SumatraPDF's 3.6 maintenance branch (up
to revision `ee062cec54`). Everything below is a difference from that base.

### Reading long documents

- **Page cache and warm-up.** While you read, SiporaPDF draws the pages around you in advance, mostly in the
  direction you are moving, so the next page is usually ready the moment you turn to it. By default it warms the whole
  document when it fits in the cache. The cache uses up to an eighth of the computer's memory (at most 12 GB), keeps
  at least 2 GB free for other programs, and steps back when free memory or Windows graphics resources run low.
  Warm-up gives way to the pages on screen, follows the window you are using, and pauses on battery power.
  **Settings > Extended render cache** switches back to SumatraPDF's standard cache. Settings: `PageCacheEnabled`,
  `PrefetchWholeDocument`, `PageCacheMiB`, `MemoryReserveMiB`.
- **Cache map.** A bar on the toolbar shows which pages are cached, partly cached, waiting or not cached, with a
  label such as `Caching 120/400`. The states differ in height and position as well as colour, and the map follows
  Windows high-contrast mode.
- **Idle recovery.** After 15 minutes without use, SiporaPDF gives cached pages back gradually, keeping the pages on
  screen, and warm-up rebuilds the cache when you return. Switching to another program keeps the cache for at least
  5 more minutes. Both times can be set under **Settings > Options** (`CacheIdleSeconds`, `CacheBackgroundSeconds`).
- **Pages are shown only when drawn at the current zoom.** A page that is not ready yet appears as a plain
  "rendering" placeholder rather than as a stretched copy of an older drawing.
- **Missed pages.** Pages that go past before they have been drawn are listed with the reason. `Ctrl + Shift + M`,
  **Settings > Review missed pages** or a click on the cache map opens the list; a missed page drawn later comes off
  it by itself. On by default (`MissedPageWarning`).
- **Spread overview.** `Ctrl + 9`, **View > Spread overview** or the Command Palette shows the whole document as a
  grid of two-page spreads, paired as in Facing or Book view and right to left for manga and right-to-left
  documents. Double-click a page to open it.
- **Fast scrolling.** `Shift` + mouse wheel scrolls three times as fast when the page has nothing to scroll sideways
  (`ShiftScrollSpeed`, 2 to 10; 1 restores sideways scrolling).
- **UI scale.** **Settings > UI Scale** makes the toolbar, tabs and sidebars larger or smaller, from 75% to 250%.
  Automatic, the default, enlarges them on 4K screens (`UIScalePercent`, `AutoUIScale`).
- **First window.** A new copy opens in a window shaped like the screen it starts on, centred, with each edge a
  quarter of the way in from the screen's edge. After that, SiporaPDF opens the way you last left it.
- **Interface text.** The About and Properties windows and the start page use Segoe UI, like the rest of the
  interface. The About and Properties windows size their text for the monitor they are on, and fit themselves again
  when dragged or moved to a monitor with a different scale.
- **Performance traces** for diagnosing speed problems: local files of timings and memory figures, off by default
  (`PerformanceTraces`).

### Formats

- **RAR 5 comic books.** RAR archives are read by unarr, with libarchive 3.8.11's RAR 5 reader as a fallback, so
  unencrypted RAR 5 `.cbr` files open, including solid archives. Password-protected archives and entries that span
  several volumes need extracting first.
- **JPEG XL images** (`.jxl`), through jxldec, taken from SumatraPDF's development branch. Animated files show their
  first frame.
- **HEIC and AVIF photos** through heicdec, SumatraPDF's own decoder from its development branch, with dav1d 1.5.5.
  HEIC photos, such as those taken on phones, now open. heicdec replaces libheif.
- **Kindle Print Replica** (`.azw4`, unencrypted): the PDF inside is shown, and **Save As** saves it as a PDF.
- **Kindle KF8 books** made of fixed-layout images now display their images. Encrypted Kindle books are not supported.
- **CHM help files** open in the built-in offline renderer by default. Setting `UseFixedPageUI = false` (under
  `ChmUI`) brings back the Windows browser engine, which can load web content that the help file refers to.
- **EPUB:** WebP images with an embedded colour profile, which showed only as a placeholder before, now appear;
  chapters marked as outside the reading order come after it; and page counts no longer include empty space at the
  end of a chapter.
- **Ebooks** in general: fixes for older CSS written with a space before the colon and for a character too wide for
  its line, and safer page caching in the ebook view.
- **Office files** (`.docx`, `.xlsx`, `.pptx`) are no longer mistaken for XPS documents.
- **Damaged comic books** stay readable: a page that cannot be decoded shows a labelled placeholder.
- The UnRAR library has been removed, as its licence terms are not compatible with the GPL. A few very old RAR
  compression methods that only UnRAR could read now need extracting first.

### Security and maintenance

- **MuPDF 1.28.7** (up from 1.27.0), the engine for PDF, XPS and EPUB, with the fixes Artifex has made since. Its
  libraries are now Brotli 1.2.1, FreeType 2.14.3, HarfBuzz 13.0.1, jbig2dec 0.20, libjpeg-turbo 3.2.1,
  libwebp 1.6.0, Little CMS 2.19.1 (lcms2mt), MuJS 1.3.10, OpenJPEG 2.5.4 (Artifex snapshot), zlib 1.3.2 and a newer
  Extract snapshot. JavaScript in PDF documents stays switched off.
- **Security fixes ported from SumatraPDF's development branch and from library maintainers**, applied to the 3.6
  code:
  - PDF: page-label arithmetic, embedded-stream handling and engine lifetimes; the Brotli decoder error path; a JBIG2
    image size check; a nesting limit for XPS metadata.
  - CHM: CHMLib decompression and directory checks, and bounds on help-file metadata.
  - Images: EXIF orientation, JPEG, TIFF and JPEG 2000 header checks.
  - Archives: limits on the number of entries and on their unpacked size in comic book archives.
  - Ebooks: MOBI, PalmDOC and HUFF/CDIC bounds and work limits; tear-down of deeply nested HTML without recursion;
    a nesting limit when converting HTML.
  - DjVu: a stream lifetime fix and a bounds check in the MMR decoder.
  - Inverse search: document-supplied file names are checked before an editor is started, and editor templates keep
    their quoting. SyncTeX files are read the same way whatever the system's number format.
  - DDE and window-message commands can no longer start external programs, and the menus and Command Palette apply
    the restricted-use permissions before anything else.
- **Stability:** fixes for cancelling a print job, for searching while switching documents and for a negative custom
  screen DPI setting; the print dialog starts at one copy instead of remembering the previous job's count.

### Installer and coexistence with SumatraPDF

- SiporaPDF has its own program name (`SiporaPDF.exe`), installation folder (`%LOCALAPPDATA%\Programs\SiporaPDF` for
  one user, `%ProgramFiles%\SiporaPDF` for all users), settings folder (`%LOCALAPPDATA%\SiporaPDF`), registry entries,
  DDE server name and window identities, so it runs beside an official SumatraPDF without touching it.
- The installer adds SiporaPDF to **Open with** for the file types it reads and leaves your default apps unchanged.
- The uninstaller checks that the folder and registry entries belong to this SiporaPDF installation before removing
  anything, removes only its own files, and keeps your settings.
- The installer checks the names of the files it unpacks, and the uninstaller runs from a protected temporary folder.
- The Windows Explorer preview and search extensions are not installed, because they would share identities with
  SumatraPDF's.
- A portable copy keeps its settings beside `SiporaPDF.exe` when a `SiporaPDF-settings.txt` file is present there.
- The manual is built into the program and opens offline (`F1`, **Help > Manual**).

### Privacy

- No update checks or downloads, no crash-report uploads, no promotions on the start page and no usage statistics.
- No thumbnails of your documents are saved for the start page.
- Performance traces are off by default and stay on your computer.
- The developer log pipe, which streams log messages to a separate log viewer, is off by default.
- See [Privacy](docs/md/Privacy.md) for what SiporaPDF does and does not do over the network.
