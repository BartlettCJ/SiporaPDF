# Material for the SiporaPDF manual

Explanations taken out of the interface so that it stays short. Each section belongs in the SiporaPDF manual when its
pages are written; this file is the source until then.

## The page cache map on the toolbar

The bar on the toolbar, just after the buttons, is a map of the whole document. The left edge stands for the first page and the
right edge for the last, so each part of the bar shows the state of the pages at that point in the document.

| What you see | What it means |
| --- | --- |
| Outline | The pages in the current view. |
| Full-height teal | Every part of the page needed at the current zoom and rotation is cached. The page will appear instantly. |
| Lower blue band | The page is partly cached. |
| Upper amber band | The page is queued or being rendered now. |
| Gray | The page is not cached. |

The states differ in height as well as colour, so they can be told apart without relying on colour alone.

The text beside the bar gives the cache state and how many pages are fully cached, for example `Caching 120/400`:

| Label | Meaning |
| --- | --- |
| Caching | Pages are being rendered ahead of where you are reading. |
| Cache ready | Every page in the document is cached. |
| Cache settled | Caching has done all it usefully can for now. At high zoom only the visible parts of pages are cached, so the map may never fill. |
| Cache paused | Caching is waiting, for example while the window is inactive or the computer is saving power. |
| Cache limited | Caching stopped early because memory, the bitmap budget or Windows graphics handles are running short. |
| Cache recovering | SiporaPDF is releasing cached pages after a period of inactivity, to give memory back to other programs. |
| Cache off | The extended cache is turned off in the settings. |

When missed-page warnings are on, the control also shows `Missed: N`, the number of pages that went past before they
were drawn. Click the control, or press **Ctrl+Shift+M**, to open the review menu: go to the first missed page,
acknowledge all of them, or jump to a particular page or range. Each entry says why the page was missed: it was
bypassed, its rendering was still pending, or its rendering failed. The same command is in the menu as **Review missed
pages**.

The map needs room on the toolbar. If the toolbar is hidden or too narrow, the map is not shown, and the missed-page
count appears in the corner of the document area instead.

## Fast Shift+wheel scrolling

`ShiftScrollSpeed` is an integer advanced setting. The default is `3`. Values `2` through `10` select a speed multiplier, values above `10` use `10`, and `1` or less keeps the original horizontal Shift+wheel action.

When the view has horizontal overflow, Shift+wheel scrolls horizontally. Otherwise it applies the multiplier to vertical wheel movement, including in Single Page views. When the wheel flips pages, the same multiplier reduces the wheel travel needed for a flip and can advance several pages per notch. Ctrl+wheel zoom, Alt+wheel, horizontal tilt-wheel messages and Windows touchpad gestures keep their existing behavior. A driver that presents touchpad scrolling to Windows as mouse-wheel input receives the mouse-wheel behavior.

## Spread overview

**Ctrl+9**, **View > Spread overview** next to **Book View**, and **Spread overview** in the command palette all toggle the grid. It opens at Fit Page and keeps the current page as the navigation point. Book and Single Page views start with a right-hand cover followed by pages 2 and 3, 4 and 5, and so on. Facing view starts with pages 1 and 2 and continues with pages 3 and 4. Right-to-left documents reverse the page positions within each spread and the spread positions along each row.

Fit Page uses the largest zoom that fits the complete grid, subject to the normal zoom limits of 8.33% to 6400%. A document that still overflows at 8.33% can be scrolled. Fit Width and Fit Content keep the current spread column count where the zoom limits allow and fit the width of that grid. At numeric zooms the grid reflows automatically. Ctrl+wheel anchors at the pointer. Zoom commands use the pointer when applicable or the centre of the view. The canvas edges can limit how far the anchor follows the pointer.

Page Up and Page Down scroll one screen. Previous and next page commands move by one spread. Horizontal scrolling is available when a single spread cell exceeds the viewport. Double-click a page to open it in the regular view. Ctrl+9 or choosing a view mode also returns to the regular view at the current page and restores the previous zoom. Reopening uses the regular layout and prior normal zoom. The overview is available for fixed-page documents outside presentation mode. Page rendering and cache warm-up continue normally, and the overview does not add or clear missed-page records.

## RAR comic book archives

SiporaPDF opens many unencrypted, single-volume RAR comic books (.cbr) made with RAR 2.x through 4.x, including solid archives supported by unarr. RAR 5 and later, some very old RAR compression methods, and entries that span volumes are unsupported. Password-protected archives require extraction first. To read an unsupported comic book, extract its images and put them in a ZIP archive with a .cbz extension.

## Privacy page facts

- SiporaPDF renders CHM files offline by default. The built-in renderer reads the
  help file's embedded content. Explicitly opening a web link can launch the
  default browser.
- Setting `ChmUI.UseFixedPageUI = false` opts into Windows' MSHTML-based CHM view.
  That browser engine can load web content referenced by the CHM file. A profile
  with an existing explicit `false` keeps that choice.
- Search and translation commands URL-encode the selected document text and pass it to the default browser.
  Built-in destinations are Google, Bing, Wikipedia, Google Scholar, Google Translate and DeepL. Most use a query
  string. DeepL receives the text in a URL fragment that its browser-side code can read. A custom selection
  handler can send the selection to its configured URL.
- **Send by Email** gives the system mail client the selected document as an attachment by file path. The client
  opens a compose window through Simple MAPI, or receives the file through its drop handler.
- Opening a network file or restoring it from a previous session can access a UNC path or mapped drive through
  Windows file I/O. An explicit profile path can also be on a network share. File contents and ordinary file
  operation metadata are exchanged with the share when Windows reads or watches the file.
- Printing to a network printer, including a network default printer invoked through the command line, passes
  rendered pages and print-job metadata to the Windows print spooler.
- New profiles have local performance tracing off. A copied settings file retains its saved UltraDiagnostics
  value. The viewer starts with the developer logging pipe turned off.
