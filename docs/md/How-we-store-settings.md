# How we store settings

## Where we store settings

SiporaPDF stores preferences and reading history in `SiporaPDF-settings.txt`. **Settings > Advanced options** opens the active file.

The default profile is `%LOCALAPPDATA%\SiporaPDF`. To keep the profile beside the portable executable, create or copy a writable `SiporaPDF-settings.txt` there before starting the viewer. The [`-appdata` command-line option](Command-line-arguments.md#list-of-command-line-options) selects a profile directory explicitly.

SiporaPDF does not save start-page thumbnails, so no pictures of your documents are written to disk. The local manual is extracted into a `manual-` subdirectory of the profile as needed. A change to the embedded archive gives the manual a new subdirectory. The viewer saves its log and copies of the bundled open-source notices under `%LOCALAPPDATA%\SiporaPDF-data`.

See [Advanced options / settings](Advanced-options-settings.md) for the settings reference.
