# Spread overview

The spread overview shows the whole document as a grid of two-page spreads, with the pages facing each other as they would in a printed book. It is a quick way to see the shape of a long document, spot a chapter opening or an illustration by its look, and jump straight to it.

![The spread overview of a 43-page test book at Fit Page](img/spread-overview.png)

## Opening and closing the overview

To open it, press `Ctrl + 9`, choose **View > Spread overview**, or run **Spread overview** from the [Command Palette](Command-Palette.md). The overview opens at **Fit Page** and starts from the page you were reading.

To go back to the regular view:

- press `Ctrl + 9` again. You return to the current page, at the zoom you had before opening the overview
- choose a view mode such as **Single Page**, **Facing** or **Book View**. This also restores your previous zoom
- double-click a page to open that page in the regular view

If you close a document while the overview is open, it reopens in the regular view, at the page you were on and with your previous zoom.

The overview is not available in presentation mode (entering presentation mode closes it) or for CHM help files.

## How pages are paired

- If you open the overview from **Facing** view, the spreads are pages 1 and 2, then 3 and 4, and so on.
- From any other view, the first page is a cover on its own, on the right, followed by pages 2 and 3, then 4 and 5, as in **Book View**.
- A page that stands on its own and is wider than a normal page, like the wide cover in the picture above, is centred in its spread.
- For documents that read right to left, or with **View > Manga Mode** turned on, the pages run right to left within each spread and the spreads run right to left along each row. You can switch Manga Mode while the overview is open.

## Zooming

The overview zooms like any other view:

- **Fit Page** (`Ctrl + 0`) uses the largest size at which the whole grid fits in the window. A very long document can still need scrolling at the smallest zoom, 8.33%.
- **Fit Width** (`Ctrl + 2`) and **Fit Content** (`Ctrl + 3`) keep the current number of spreads in each row and make that grid fill the width of the window.
- At a fixed zoom, such as 50%, each row holds as many spreads as fit across the window, and the grid reflows when you resize the window.
- `Ctrl` + mouse wheel, `+` and `-` zoom around the mouse pointer when it is over the document, and around the centre of the window otherwise.

## Moving around

- Scroll with the mouse wheel or the scrollbars, as in a continuous view.
- `Page Up` and `Page Down` scroll by one screen.
- Next page and previous page (`n` and `p`, or the arrow buttons on the toolbar) move one spread at a time.
- `Home` and `End` go to the first and last page.
- When a single spread is wider than the window, you can also scroll sideways.

Pages that have not been drawn yet stay blank until they are ready. Rendering and [cache warm-up](Page-cache.md) carry on as usual while the overview is open. The overview does not add pages to the [missed pages](Missed-pages.md) list, and does not clear them from it.

## Shortcut and command

The overview's command is `CmdSpreadOverview`. You can [give it a different keyboard shortcut](Customizing-keyboard-shortcuts.md).
