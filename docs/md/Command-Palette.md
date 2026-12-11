# Command Palette

Available commands depend on the SiporaPDF build and the current document.

## Commands

Open the Command Palette with `Ctrl + K`:

- run SiporaPDF commands in the default view or with `>`
- `#` : open previously opened files
- `@` : switch to another tab
- `:` : combined view (as in SumatraPDF before 3.6)

How to use it:

- press `Ctrl-K` to show command palette window
- enter text to narrow down list of matches
- `up` / `down` arrow navigate between matches
- `Enter` to execute selected match (or double-click with mouse)
- `Escape` to close the window (or click outside of it)

By default it shows available commands.

## Tabs

Type `@` to switch between opened tabs:

![Command Palette](img/command-palette-tabs.png)

## File History

Type `#` to open a file from history of opened files.

## Combined view

Type `:` for the combined view used in SumatraPDF 3.4 and 3.5.

## Replicate 3.4 and 3.5 behavior

SumatraPDF 3.6 changed the default Command Palette view from combined (`:`) to commands (`>`). SiporaPDF uses the same default.

You can replicate pre-3.6 behavior by adding to [advanced settings](./Advanced-options-settings.md):

```
Shortcuts [
  [
    Key = Ctrl + K
    Cmd = CmdCommandPalette :
  ]
]
```

The default for `Ctrl + K` keyboard shortcut is `CmdCommandPalette` [command](./Commands.md).

This changes it to `CmdCommandPalette :`, which replicates 3.4/3.5 behavior.
