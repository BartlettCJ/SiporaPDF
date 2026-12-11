# Idle recovery

A large [page cache](Page-cache.md) makes reading fast, but it holds memory that other programs could use. When you leave SiporaPDF alone for a while, it gives that memory back, step by step. When you return, warm-up builds the cache up again.

## When recovery starts

Recovery starts once no SiporaPDF window has been used for 15 minutes. Scrolling, turning pages, zooming, switching tabs and bringing a SiporaPDF window back to the front all count as using it. Reading one page for a long time without moving counts as idle too, but the pages on screen are always kept.

When you switch to another program, or when the document area is completely covered by other windows or minimized, SiporaPDF keeps the cache for at least 5 more minutes, even if the idle time has already run out. Thanks to this grace period, a short visit to another program does not cost you the cache.

## What happens during recovery

- The [cache map](Page-cache-map.md) shows **Cache recovering**, and warm-up stops.
- Cached pages are released gradually: about half within the first two minutes, three quarters after seven minutes, and the rest after about 27 minutes. The least useful pages go first, and pages still visible on screen are kept.
- As soon as you use SiporaPDF again, recovery stops and warm-up starts filling the cache again.

## Changing the times

Choose **Settings > Options...** and use the **Cache recovery (minutes)** section:

- **Idle time before recovery** sets how long SiporaPDF must be unused before recovery starts, from 1 to 60 minutes. The default is 15.
- **Grace after focus loss or cover** sets how long the cache is kept after you switch away or the window is covered, from 5 to 60 minutes. The default is 5.

The same times can be set to the second with these [advanced settings](Advanced-options-settings.md):

| Setting | Default | What it does |
| --- | --- | --- |
| `UltraIdleSeconds` | `900` | Idle time before recovery, in seconds, from 5 to 3600. |
| `UltraBackgroundGraceSeconds` | `300` | Grace period after switching away or being covered, in seconds, from 300 to 3600. |

The Options dialog keeps a value set to the second in the advanced settings unless you change that field.
