# The page cache map

The bar on the toolbar, just after the buttons, is a map of the [page cache](Page-cache.md). It shows at a glance which pages of the document are ready to appear instantly. Hover over it for a short reminder of what it is.

## Reading the map

The left edge of the bar stands for the first page and the right edge for the last, so each part of the bar shows the pages at that point in the document.

| What you see | What it means |
| --- | --- |
| Outline | The pages in the window now. |
| Full-height teal | The page is fully cached at the current zoom and rotation. It will appear instantly. |
| Blue band in the lower half | Part of the page is cached. |
| Amber band in the upper half | The page is waiting to be drawn, or is being drawn now. |
| Gray | The page is not cached. |

The states differ in height and position as well as in colour, so you can tell them apart without relying on colour. In Windows high-contrast mode all three use the system highlight colour and are told apart by height and position alone.

## The label

The text above the map gives the state of the cache and how many pages are fully cached, for example `Caching 120/400`.

| Label | What it means |
| --- | --- |
| Caching | Pages are being drawn ahead of where you are reading. |
| Cache ready | Every page of the document is cached. |
| Cache settled | Warm-up has done all it usefully can for now. At high zoom only the visible parts of pages are drawn, so the map may never fill. |
| Cache paused | Warm-up is waiting, because another SiporaPDF window is being warmed or because the computer is running on battery or with battery saver on. |
| Cache limited | Warm-up stopped early because the cache is full, free memory is low, or Windows graphics resources are running short. See [memory limits](Page-cache.md#memory-limits). |
| Cache recovering | SiporaPDF is giving memory back after a period of inactivity. See [idle recovery](Idle-recovery.md). |
| Cache off | The extended cache is turned off, in **Settings > Options...** or with the `PageCacheEnabled` setting. See [turning the extended cache off](Page-cache.md#turning-the-extended-cache-off). |

When [missed-page warnings](Missed-pages.md) are on, the label also shows the number of missed pages, for example `Caching 120/400 | Missed: 3`. Click anywhere on the map, or press `Ctrl + Shift + M`, to review them.

## When the map is not shown

The map needs some free room on the toolbar. If the toolbar is hidden or the window is too narrow, the map is not shown, and the missed-page count moves to the bottom-right corner of the document area while there are missed pages.
