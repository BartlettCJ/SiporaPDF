# Command-line arguments

For command-line arguments for the installer see [this page](Installer-cmd-line-arguments.md).

You can launch SiporaPDF with additional command-line options: `SiporaPDF.exe [argument ...] [filepath ...]`.

All arguments start with dash (-). Some arguments are followed by additional parameter.

Anything that is not recognized as a known option is interpreted as a file path so it's possible to mix file paths and command-line arguments.

## List of command line options

- `-presentation` : start in [presentation view](Scrolling-and-zooming.md#presentation-mode). It shows one page or two facing pages, following the document's view; add `-view`, for example `-view facing`, to choose it.
- `-fullscreen` : start in full screen view
- `-new-window` : when opening a file, always open it in a new window, as opposed to in a tab (**ver 3.2+**)
- `-open-dialog` : show the Open dialog first. The files you choose open as if they had been given on the command line, so they go to a running SiporaPDF when `ReuseInstance` or tabs are on. Closing the dialog without choosing ends the program. Ignored when file paths are given. The **Open file...** entry in the taskbar menu uses it.
- `-appdata <directory>` : select the [profile directory](How-we-store-settings.md), including `SiporaPDF-settings.txt`.
- `-restrict` : start with the [restricted-use policy](Configure-for-restricted-use.md) for kiosk-like use.
- `-version` or `--version` as the first argument prints the release version, Windows architecture, build revision, upstream revision and MuPDF version, then exits.

## Navigation options

- `-named-dest <destination-name>` : searches the first indicated file for a destination or a table-of-contents entry (or starting with version 3.1 also a page label) matching destination-name and scrolls the document to it. Combine with -reuse-instance if the document is already open.
- `-page <pageNo>` : scrolls the first indicated file to the indicated page. Combine with -reuse-instance if the document is already open.
- `-view <view-mode>` : set view mode for the first indicated file. Available view modes:
    - `"single page"`
    - `"continuous single page"`
    - `facing`
    - `"continuous facing"`
    - `"book view"`
    - `"continuous book view"`

     Notice that options with space have to be surrounded by "" quotes.

    Combine with `-reuse-instance` if the document is already open.

- `-zoom <zoom-level>` : Sets the zoom level for the first indicated file. Alternatives are "fit page", "fit width", "fit content" or any percentage value. Combine with -reuse-instance if the document is already open.
- `-scroll <x,y>` : Scrolls to the given coordinates for the first indicated file. Combine with `-reuse-instance` if the document is already open.
- `-search <term>` : start a search in a document, e.g. `SiporaPDF.exe -search "foo" bar.pdf`.

## Send DDE commands

- `-dde <command>` : send [DDE commands](DDE-Commands.md) to the running instance with the same executable and profile, e.g. `-dde '[Open("C:\Docs\example.pdf")]'`. Include the same `-appdata` value if the viewer was started with one. Use absolute file paths and quote arguments for your shell.

## Printing options

- `-print-to-default` : prints all files indicated on this command line to the system default printer. After printing, SiporaPDF exits immediately (check the error code for failure).
- `-print-to <printer-name>` : prints all files indicated on this command line to the named printer. After printing, SiporaPDF exits immediately (check the error code for failure). E.g. `-print-to "Microsoft XPS Document Writer"` prints all indicated files to the XPS virtual printer.
- `-print-settings <settings-list>`
    - used in combination with `-print-to` and `-print-to-default`. Allows to tweak some of the printing related settings without using the Print dialog. The settings-list is a comma separated list of page ranges and advanced options such as
        - `even` or `odd`.
        - `portrait` or `landscape` : can provide 90 degree rotation of contents (NOT the rotation of paper which must be pre-set by the choice of printer defaults)
        - `noscale`, `shrink` and `fit`
        - `color` or `monochrome`
        - `duplex`, `duplexshort`, `duplexlong` and `simplex`
        - `bin=<num or name>` : select tray to print to
        - `paper=<page size>` : page size is `A2`, `A3`, `A4`, `A5`, `A6`, `letter`, `legal`, `tabloid`, `statement`
    - e.g. `-print-settings "1-3,5,10-8,odd,fit,bin=2"` prints pages 1, 3, 5, 9 (i.e. the odd pages from the ranges 1-3, 5-5 and 10-8) and scales them so that they fit into the printable area of the paper.
    - `-print-settings "3x"` : prints the document 3 times
- `-silent` : used in combination with `-print-to` and `-print-to-default`. Silences any error messages related to command line printing.
- `-print-dialog` : displays the Print dialog for all the files indicated on this command line.
- `-exit-when-done` : used in combination with `-print-dialog` (and `-stress-test`). Exits SiporaPDF after the Print dialog has been dismissed and the document printed.

## Options related to forward/inverse search (for LaTeX editors)

- `-forward-search "<sourcepath>" <line> "<pdfpath>"`: performs a forward search from a LaTeX source file to a loaded PDF document (using PdfSync or SyncTeX). This is an alternative to the ForwardSearch DDE command. E.g. `-forward-search "/path/to/main.tex" 123 "/path/to/main.pdf"` highlights all text related to line 123 in main.tex.
- `-reuse-instance` : reuse a running SiporaPDF instance with the same executable and profile to open the indicated files. Set `ReuseInstance` to make reuse the default.
- `-inverse-search <command-line>` : sets the command line to be used for performing an inverse search from a PDF document (usually back to a LaTeX source file). The inverse search command line can also be set from the Setting dialog. Use the variable %f for the current filename and %l for the current line.
[Deprecated]: This setting is exposed in the Options dialog after the first PDF document with corresponding .synctex or .pdfsync file has been loaded. Alternatively, use the corresponding advanced setting instead.
- `-fwdsearch-offset <offset> -fwdsearch-width <width> -fwdsearch-color <hexcolor> -fwdsearch-permanent <flag>` : allows to customize the forward search highlight. Set the offset to a positive number to change the highlight style to a rectangle at the left of the page (instead of rectangles over the whole text). The flag for `-fwdsearch-permanent` can be 0 (make the highlight fade away, default) or 1.
[Deprecated]: Use the corresponding advanced settings instead.

## Developer options

- `-console` : Opens a console window alongside SiporaPDF for accessing (MuPDF) debug output.
- `-stress-test <path> [file-filter] [range] [cycle-count]`
    : Renders all pages of the indicated file/directory for stability and performance testing. E.g.:

    ```
    -stress-test file1.pdf 25x
    -stress-test file2.pdf 1-3
    -stress-test dir *.pdf;*.xps 15- 3x
    ```

    renders file1.pdf 25 times, renders pages 1 to 3 of file2.pdf and renders all but the first 14 PDF and XPS files from dir 3 times.

- `-bench <filepath> [page-range]` : Renders all pages (or just the indicated ones) for the given file and then outputs the required rendering times for performance testing and comparisons. Often used together with `-console`.

## Deprecated options

The following options just set values in the settings file and may be removed in any future version:

- `-bg-color <hexcolor>` : changes the yellow background color to a different color. For example, `-bg-color #999999` sets gray. Use `MainWindowBackground` in [advanced settings](Advanced-options-settings.md#settings) instead.
- `-esc-to-exit` : lets Escape close SiporaPDF. Use `EscToExit` in [advanced settings](Advanced-options-settings.md#settings) instead.
- `-set-color-range <text-hexcolor> <background-hexcolor>` : Uses the given two colors for foreground and background and maps all other colors used in a document in between these two. E.g. `-set-color-range #dddddd #333333` displays soft white text on a dark gray background. [Deprecated]: Use the TextColor and BackgroundColor settings for FixedPageUI instead.
- `-lang <language-code>` : set the interface language, e.g. `-lang de`. Use `UiLanguage` in [advanced settings](Advanced-options-settings.md#settings) instead.
- `-manga-mode <mode>` : set right-to-left comic book reading with `true` or `1`, or turn it off with `false` or `0`. Use `ComicBookUI.CbxMangaMode` in [advanced settings](Advanced-options-settings.md#settings) instead.
- `-invert-colors`

