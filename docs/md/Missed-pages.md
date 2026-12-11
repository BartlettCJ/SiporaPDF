# Missed pages and review

When you move quickly through a document, a page can go past before it has been drawn on screen. SiporaPDF keeps a list of these missed pages, so that you can go back to them. It is useful when you read a long document carefully and want to be sure you have seen every page.

## The Missed counter

The number of missed pages appears on the toolbar, in the label above the [page cache map](Page-cache-map.md), for example `Caching 120/400 | Missed: 3`.

If the toolbar is hidden or too narrow for the cache map, the counter appears in the bottom-right corner of the document area instead, and only while there are missed pages.

## What counts as missed

A page counts as seen once it has been drawn at full quality, with a fair part of it on screen (at least a fifth of what fits in the window).

A page is added to the list when you move past it without that happening while you move through the document step by step: with the mouse wheel, the arrow keys, `Page Down` or `Space`, the next and previous page commands, or the scrollbar arrows and track.

Jumps do not count the pages in between. Going to a page by number, `Home` and `End`, following a link or a bookmark, dragging the scrollbar thumb, changing the zoom and resizing the window all start afresh from the new position.

If you later go back to a missed page and it is drawn properly, it comes off the list by itself. Each open document has its own list, which starts empty each time the document is opened or reloaded. The [spread overview](Spread-overview.md) neither adds pages to the list nor removes them.

## Reviewing missed pages

Click the counter, press `Ctrl + Shift + M`, or choose **Settings > Review missed pages** to open the review menu:

- **Go to first missed page**
- **Acknowledge all missed pages** clears the list, once you have dealt with the pages or decided they do not matter
- below these, each missed page or range of pages, with the reason it was missed. Choose one to go to it.

The menu lists up to 250 ranges. If there are more, its last line says **Additional ranges remain**. If no pages have been missed, SiporaPDF shows "No pages to review."

The reasons are:

| Reason | Meaning |
| --- | --- |
| bypassed | The page was skipped over in a single movement and never came into the window. |
| not displayed | The page came into the window, but too little of it was drawn to count as seen, for example when only a thin strip of it was visible. |
| rendering was pending | The page was in the window, but was still being drawn when you moved on. |
| rendering failed | The page could not be drawn. |

## Turning the warnings off

Missed-page warnings are on by default. To turn them off, set the `UltraMissedPageWarning` [advanced setting](Advanced-options-settings.md) to `false`:

```
UltraMissedPageWarning = false
```

SiporaPDF then stops keeping the list and hides the counter.

While the warnings are on, a page that is not ready yet is shown as a plain placeholder rather than as an old or stretched image. See [what you see while a page is drawn](Page-cache.md#while-a-page-is-being-drawn).
