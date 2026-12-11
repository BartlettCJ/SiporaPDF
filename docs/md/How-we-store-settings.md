# How we store settings

## Where we store settings

SiporaPDF stores preferences and reading history in `SumatraPDFUltra-settings.txt`. **Settings > Advanced options** opens the active file.

The portable viewer uses `UltraProfile` beside the executable when that directory is writable. The installed viewer, or a portable copy in a read-only directory, uses `%LOCALAPPDATA%\SiporaPDF`. The [`-appdata` command-line option](Command-line-arguments.md#list-of-command-line-options) selects a different profile directory.

Thumbnails for the start page go into the `sumatrapdfcache` subdirectory. The local manual is extracted into a `manual-` subdirectory of the profile as needed. A change to the embedded archive gives the manual a new subdirectory.

See [Advanced options / settings](Advanced-options-settings.md) for the settings reference.
