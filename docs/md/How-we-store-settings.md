# How we store settings

## Where we store settings

SiporaPDF stores preferences and reading history in `SiporaPDF-settings.txt`. **Settings > Advanced options** opens the active file.

The default profile is `%LOCALAPPDATA%\SiporaPDF`. To keep the profile beside the portable executable, create or copy a writable `SiporaPDF-settings.txt` there before starting the viewer. The [`-appdata` command-line option](Command-line-arguments.md#list-of-command-line-options) selects a profile directory explicitly.

Start-page thumbnails, and the pictures of each document's last view that the start page shows on hover, are saved as PNG files in the `sumatrapdfcache` subdirectory of the profile; [Privacy](Privacy.md#what-siporapdf-keeps-on-your-computer) describes how to turn them off and clear them. The local manual is extracted into a `manual-` subdirectory of the profile as needed. A change to the embedded archive gives the manual a new subdirectory. The viewer saves its log and copies of the bundled open-source notices under `%LOCALAPPDATA%\SiporaPDF-data`.

See [Advanced options / settings](Advanced-options-settings.md) for the settings reference.
