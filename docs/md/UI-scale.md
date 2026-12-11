# UI scale

UI scale makes SiporaPDF's own interface larger or smaller: the toolbar and its icons, the tabs, the sidebars, and the text in them. It works on top of the display scaling set in Windows. It does not change the size of the document; use [zoom](Scrolling-and-zooming.md) for that.

It is most useful on large, high-resolution screens, where the interface can look small even when Windows scaling is set correctly.

## Choosing a scale

Choose **Settings > UI Scale (applies on restart)** and pick:

- **Automatic (larger on 4K)**, the default
- a fixed size from **75%** to **250%**, in steps of 25%

Then restart SiporaPDF to apply the new scale.

## Automatic scale

On a screen of at least 3200 × 1800 pixels, such as a 4K monitor, Automatic enlarges the interface according to the Windows display scale:

| Windows display scale | SiporaPDF UI scale |
| --- | --- |
| 100% or 125% | 150% |
| 150%, 175% or 200% | 125% |
| 225% or more | 100% |

On smaller screens, Automatic uses 100%.

## Settings

The menu sets these two [advanced settings](Advanced-options-settings.md), which you can also edit directly:

| Setting | Default | What it does |
| --- | --- | --- |
| `UltraAutoUIScale` | `true` | Uses the automatic scale. It only applies while `UltraUIScalePercent` is `100`. |
| `UltraUIScalePercent` | `100` | A fixed UI scale in percent, from 75 to 250. Values outside that range are treated as the nearest limit. |

Changes to either setting apply the next time SiporaPDF starts.
