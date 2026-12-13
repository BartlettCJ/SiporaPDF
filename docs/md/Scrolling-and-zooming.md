# Scrolling and navigating

There are many ways to navigate around the document.

## Scrolling with keyboard

`Up`, `Down`, `Left`, `Right` refers to arrow keys.

* `k`, `j`, `h`, `l` : scroll up / down / left / right
* `Up`, `Down` : scroll up / down
* `n`, `Left` : go to next page (aligns top of page with top of window)
* `p`, `Right` : go to previous page (aligns top of page with top of window)
* `Shift + Down`, `Shift + Up` : scroll forward / backward by a page
* `Space`, `Shift + Space` : scroll forward / backward by a page
* `Home`, `End` : go to first / last page
* `g`, `Ctrl + g` : go to page (text field in toolbar or dialog if toolbar not shown)

## Scrolling with mouse and touch pad

* click on scrollbar to scroll up or down by page
* `Shift` + click on scrollbar : scrolls to that position
* scroll up / down with mouse scroll wheel or touch pad scrolling gesture
* press `Alt` while scrolling : scrolls faster (by half page instead of by line)
* press `Shift` while scrolling : scrolls several times faster, see [fast scrolling](#fast-scrolling) below
* mouse over scrollbar : scrolls faster (by half page instead of by line)

## Fast scrolling

Hold `Shift` while turning the mouse wheel to move through the document several times faster than usual. It is a quick way to skim a long document without letting go of the mouse.

With the default speed of 3:

* where the wheel scrolls the page, each notch scrolls three times as far as usual
* where the wheel turns whole pages (in a non-continuous view where the page fits the window), each notch turns three pages, or three spreads

When the page is wider than the window, so that there is something to scroll sideways, `Shift` + wheel scrolls sideways instead, as it always has.

Set the speed with the `ShiftScrollSpeed` [advanced setting](Advanced-options-settings.md):

```
ShiftScrollSpeed = 3
```

* `2` to `10` : how many times faster than usual. Values above `10` count as `10`.
* `1` or less : turns fast scrolling off, so `Shift` + wheel always scrolls sideways, as in SumatraPDF

Other wheel actions are unchanged: `Ctrl` + wheel still zooms, `Alt` + wheel still scrolls by half a page, and tilting the wheel sideways still scrolls sideways. Scrolling that Windows recognizes as a touchpad gesture is not affected. Some touchpad drivers pass their scrolling to Windows as mouse-wheel turns, and then `Shift` + touchpad scrolling behaves like the mouse wheel.

# Zooming and changing view

## With keyboard

* `+`, `-` : zoom in / out
* `Ctrl + +`, `Ctrl + -` : zoom in / out
* `Ctrl + y` : dialog to set custom zoom level (between 8.3% and 6400%)
* `c` : toggle continuous view
* `Ctrl + 0` : set zoom to fit whole page (or pages in multi-column view)
* `Ctrl + 1` : set 100% zoom
* `Ctrl + 2` : set zoom to fit width of page (or pages in multi-column view)
* `Ctrl + 3` : set zoom to fit content (like fit whole page but we auto-remove borders)
* `Ctrl + 6` : single page view i.e. single column
* `Ctrl + 7` : facing view i.e. 2 columns (pages)
* `Ctrl + 8` : 2 columns (pages) but offset by one page
* `Ctrl + 9` : [spread overview](Spread-overview.md), the whole document as a grid of two-page spreads (press again to go back)

## With mouse

* `Ctrl` + mouse scroll wheel : zoom in / out
* `Ctrl` + touch pad scroll gesture : zoom in / out
* pinch zoom gesture on touch screen

## Presentation mode

`F5` (or `Ctrl + L`, `Shift + F11`) fills the screen with the document and nothing else. Presentation keeps the layout of the view you were in, but never scrolls continuously: single page and continuous view show one page, facing view shows two facing pages, and book view shows the cover on its own and then pairs. The pages are zoomed to fit the screen, with the usual gap between two pages.

While presenting:

* `Ctrl + 6`, `Ctrl + 7` and `Ctrl + 8` switch between one page, two facing pages and book view
* when two pages are shown, turning the page moves to the next or previous pair. This applies to a left click (forward), a right click (back), `Space`, the arrow keys, `Page Down` / `Page Up`, the mouse wheel, `Home` and `End`. An odd page left at the end is shown alone. Documents that read right to left, and comic books in Manga Mode, keep their right-to-left order
* `c` (continuous view) and `Ctrl + 9` ([spread overview](Spread-overview.md)) do nothing
* `.` or `b` makes the screen black and `w` makes it white. A click, or a letter key, shows the pages again
* `Esc`, or a double-click in the top right corner, ends the presentation

When the presentation ends, the document returns to the view and zoom it had before, whatever layout you chose while presenting, and that earlier view is the one saved for the document. With the `-presentation` [command-line argument](Command-line-arguments.md), add `-view` to choose the view the presentation starts from.

## Navigating history

Certain actions add navigation point. You can go back and forward in the history of navigation points (similar to browser back button) with:
* `Alt + Left`, `Backspace` : go back in history
* `Alt + Right`, `Shift + Backspace` : go forward in history

Actions that add navigation point:
* explicitly going to a page (`g`, `Ctrl + g`)
* clicking on links within documents
* going to a page via Bookmarks tree view
* navigating via favorites (`Ctrl + b`)

## Navigating between tabs

* `Ctrl + Tab` : next tab
* `Ctrl + Shift + Tab` : previous tab
* `Ctrl + Page Down` : next tab
* `Ctrl + Page Up` : previous tab

## Moving tabs

**v.3.6+**

* `Ctrl + Shift + Page Down` : move tab right
* `Ctrl + Shift + Page Up` : move tab left

## Navigating between files

* `Shift + Control + Right` : go to next file in current folder
* `Shift + Control + Left` : go to previous file in current folder

# Related commands

You can [assign your own keyboard shortcuts](Customizing-keyboard-shortcuts.md). Here are related commands:

* `CmdScrollUp`, `CmdScrollDown`
* `CmdScrollLeft`, `CmdScrollRight`
* `CmdScrollUpHalfPage`, `CmdScrollDownHalfPage`
* `CmdScrollLeftPage`, `CmdScrollRightPage`
* `CmdScrollDownPage`, `CmdScrollUpPage`
* `CmdGoToNextPage`, `CmdGoToPrevPage`
* `CmdGoToFirstPage`, `CmdGoToLastPage`
* `CmdNavigateBack`, `CmdNavigateForward`
* `CmdOpenNextFileInFolder`, `CmdOpenPrevFileInFolder`

Tab commands:

* `CmdNextTab`, `CmdPrevTab`, `CmdNextTabSmart`, `CmdPrevTabSmart`

Zooming and view commands:

* `CmdZoomIn`, `CmdZoomOut`
* `CmdZoomCustom`
* `CmdZoomFitPage`
* `CmdZoomActualSize`
* `CmdZoomFitWidth`
* `CmdZoomFitContent`
* `CmdSpreadOverview`
