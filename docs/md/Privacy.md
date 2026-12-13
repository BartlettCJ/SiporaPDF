# Privacy

SiporaPDF works on your computer. It has no account and nothing to sign in to, and it does not send anything about
you or your documents anywhere on its own. This page describes what it does and does not do over the network, and
what it keeps on your computer.

## What SiporaPDF does not do

- It does not check for updates or download anything. To hear about new versions, watch the project's Releases page
  on GitHub.
- It does not send crash reports.
- It does not collect usage statistics.
- It does not show promotions or fetch content for the start page.
- It does not run JavaScript in PDF documents, so a document cannot run scripts of its own.

The internet functions that SumatraPDF uses for updates and crash reports are switched off in SiporaPDF's code.

## When SiporaPDF reaches the network

Some things you choose to do hand information to another program or service, which may then use the network:

- **Links in a document.** Clicking a web or e-mail link opens it in your browser or mail program. By default,
  `http`, `https`, `mailto` and `file` links are opened; other kinds are ignored.
- **Searching and translating selected text.** The **Search with** and **Translate with** commands (Google, Bing,
  Wikipedia, Google Scholar, Google Translate and DeepL) open your browser with the selected text in the web
  address, so the text goes to that service. A search command you add yourself with the `SelectionHandlers`
  [setting](Advanced-options-settings.md) works the same way.
- **Send by E-mail** gives the document to your mail program as an attachment. Nothing is sent until you send the
  message.
- **Files on network drives, network printers and other programs.** Opening a file from a network share, printing
  to a network printer, or starting a program you have set up (an [external viewer](Customize-external-viewers.md),
  a [LaTeX editor](LaTeX-integration.md) or Ghostscript for PostScript files) goes through Windows or that program in
  the usual way.
- **Links in Help > About** open web pages in your browser when you click them.
- **CHM help files.** By default, SiporaPDF shows CHM files with its built-in renderer, which reads only what is inside
  the file. If you set `UseFixedPageUI = false` under `ChmUI` in the
  [advanced settings](Advanced-options-settings.md), CHM files are shown with the Windows browser engine instead,
  which can load web content that the help file refers to.

The manual is built into SiporaPDF and opens from your computer, without an internet connection.

To turn off the search and translate commands, or to limit which kinds of link open, use a restriction policy: set
`InternetAccess = 0` or change `LinkProtocols`, as described in
[Configure for restricted use](Configure-for-restricted-use.md).

## What SiporaPDF keeps on your computer

- **Settings and reading history.** `SiporaPDF-settings.txt` holds your preferences and the list of documents you
  have opened, with the page and zoom for each. It is in `%LOCALAPPDATA%\SiporaPDF`, or beside `SiporaPDF.exe` for a
  portable copy, or in the folder given with `-appdata`. See [Where settings are stored](How-we-store-settings.md).
  To stop SiporaPDF remembering documents, untick **Save history** at the top of the start page
  (`RememberOpenedFiles = false`); it offers to clear what it has kept, and while it is off the start page shows only
  pinned documents. **Clear history** beside it clears the list, with each document's place, settings and pictures,
  and asks first whether to clear pinned documents too. The **Clear History** command in the
  [Command Palette](Command-Palette.md) also clears the list.
- **Start-page thumbnails.** For the documents listed on the start page, SiporaPDF saves a small picture of the
  first page as a PNG file in the `sumatrapdfcache` folder inside the settings folder, so that the start page can show
  it. When a document closes, it also saves a picture of what was on screen at that moment, which the start page
  shows when you point at the document: this one shows the page or pages you were reading, at your zoom and scroll
  position, so it reveals more of what you read than the first page does. A document open in several windows at
  once gets one such picture per window. Untick **Save thumbnails** at the top of the start page, or in
  **Settings > Options...**, to stop saving and showing both kinds (`SaveThumbnails = false` in the
  [advanced settings](Advanced-options-settings.md)). **Clear thumbnails** on the start page deletes the saved
  pictures, asking first whether to keep those of pinned documents, and so does turning off **Remember opened files**
  in Options; **Remove From History** and **Clear history** delete a document's pictures with its entry. A
  password-protected document gets pictures only if SiporaPDF remembers its password.
- **Windows recent items.** Like many Windows programs, SiporaPDF adds the documents you open to Windows' own list of
  recent items, which the taskbar also shows for SiporaPDF. It adds none while **Save history** is off, and **Clear
  history** removes the documents it clears from that list. File Explorer can add a document you open from it on its
  own.
- **The manual.** When you open Help, the manual is unpacked into a `manual-` folder in the settings folder.
- **Logs and notices.** A log file, `SiporaPDF-log.txt`, is written only when you ask for one (the **Show Logs**
  command or the `-log` option). It can contain the names of files you opened. It goes in
  `%LOCALAPPDATA%\SiporaPDF-data`, together with a copy of the open-source notices when you open them from
  **Help > About**.
- **The installer** records SiporaPDF in the Windows registry, as **Installed apps** and **Open with** need, and it
  writes a setup log to your temporary folder only when you run it with `-log` or when setup fails.

Uninstalling SiporaPDF does not remove your settings. To remove them, delete `%LOCALAPPDATA%\SiporaPDF` and
`%LOCALAPPDATA%\SiporaPDF-data`.

## Performance traces

SiporaPDF can record performance traces, which help when a document is slow to display. They are **off by default**.
To turn them on, set this [advanced setting](Advanced-options-settings.md) and restart SiporaPDF:

```
PerformanceTraces = true
```

The traces are written as CSV files in the settings folder. They hold timings, page numbers, page counts, and the
memory, processor time and Windows graphics resources that SiporaPDF used. Documents are identified only by a
number counted from 1 in each session: the traces contain no file names, text or pictures from your documents. When
a trace file reaches 8 MB it is kept as the previous copy and a new one is started, so the traces never take more
than about 16 MB. They stay on your computer unless you choose to share them, for example with a bug report.

A settings file copied from an earlier setup keeps the value it already has for this setting.
