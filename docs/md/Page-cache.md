# Page cache and warm-up

SiporaPDF keeps the pages it has drawn in memory and, while you read, draws the pages around you in advance. When you turn the page, the next one is usually ready and appears at once. This is the extended render cache. It is on by default, and the [cache map](Page-cache-map.md) on the toolbar shows what it holds.

## Warm-up

Drawing pages in advance is called warm-up. It works like this:

- The pages on screen always come first. Warm-up only draws ahead when nothing on screen is waiting to be drawn.
- It works outward from where you are, mostly in the direction you are moving: first the next four pages (or spreads), then three ahead for every one behind.
- With `PrefetchWholeDocument` on, as it is by default, warm-up carries on until the whole document is cached, as far as the [memory limits](#memory-limits) allow. With it off, warm-up stops after about 13 pages or spreads ahead and 3 behind.
- Only the document in the current tab is warmed. When several SiporaPDF windows are open, one window is warmed at a time: the one you are using, or else one that is still visible on screen.
- Warm-up pauses while the computer runs on battery or has Windows battery saver turned on.
- At high zoom, when a page is several times larger than the window, only the parts you can see are drawn, and warm-up stops there.

When you change the zoom or rotate the document, the pages have to be drawn again at the new size, and warm-up starts over from where you are.

## Memory limits

The cache uses a share of your computer's memory and leaves room for other programs:

- **Cache size.** By default the cache can use an eighth of the computer's memory, up to 12 GB. On a computer with 16 GB of memory, that is 2 GB.
- **Free memory.** By default SiporaPDF keeps at least 2 GB, or an eighth of the computer's memory if that is more, free for other programs. When free memory drops below that, it releases cached pages and pauses warm-up for a few seconds.
- **Windows graphics resources.** Windows limits how many graphics objects one program can hold. SiporaPDF stops warming and releases cached pages well before reaching that limit.

When one of these limits stops warm-up, the cache map says **Cache limited**.

When SiporaPDF needs to release cached pages, it lets go of the least useful ones first: pages of documents that are not on screen, then pages behind your position before pages ahead of it, the farthest first. The pages on screen are kept.

After a period of inactivity, SiporaPDF also gives memory back gradually. See [idle recovery](Idle-recovery.md).

## While a page is being drawn

With the extended cache or [missed-page warnings](Missed-pages.md) on, SiporaPDF only shows pages that have been drawn at the current zoom. A page that is not ready yet appears as a plain placeholder reading "Page 12 - rendering", or "Page 12 - rendering failed" if it cannot be drawn, rather than as an enlarged or reduced copy of an earlier drawing. What you see is always the page as it looks at the current zoom.

## Turning the extended cache off

To turn the extended cache off for a while, choose **Settings > Options...** and tick **Turn extended render cache off until next restart**. It goes off at once and comes back on the next time SiporaPDF starts. To turn it back on sooner, untick the box. With it off, SiporaPDF uses the smaller standard cache of SumatraPDF, which draws only the neighbouring pages in advance, and the cache map shows **Cache off**.

To keep it off every time SiporaPDF starts, set the `PageCacheEnabled` [advanced setting](Advanced-options-settings.md) to `false`:

```
PageCacheEnabled = false
```

The box in Options is then ticked when SiporaPDF starts. Unticking it, or changing it in any other way and choosing **OK**, sets `PageCacheEnabled` back to `true`, so from then on the box again applies until the next restart only.

## Settings

These [advanced settings](Advanced-options-settings.md) control the cache:

| Setting | Default | What it does |
| --- | --- | --- |
| `PageCacheEnabled` | `true` | `false` turns the extended cache off every time SiporaPDF starts, as described [above](#turning-the-extended-cache-off). |
| `PrefetchWholeDocument` | `true` | `true` warms the whole document when it fits in the cache. `false` warms only the pages near you. |
| `PageCacheMiB` | `0` | The largest size of the cache, in MiB. `0` chooses it automatically, as described above. |
| `MemoryReserveMiB` | `0` | How much memory to keep free for other programs, in MiB. `0` chooses it automatically. At most a third of the computer's memory is kept free. |

The settings for idle recovery are described on the [idle recovery](Idle-recovery.md) page.
