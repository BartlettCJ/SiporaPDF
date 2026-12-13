# SiporaPDF

![SiporaPDF: a high-performance fork of SumatraPDF](gfx/SiporaPDF-about-hidpi.png)

SiporaPDF is a free document viewer for 64-bit Windows. It opens PDF, EPUB, Kindle (MOBI and AZW3), FictionBook, comic
book archives, DjVu, XPS, CHM and image files, and it is built for reading long and graphically demanding documents:
pages are rendered in advance ahead of you and cached for an extended period afterwards, so turning the page is
usually instant, and it keeps track of pages that went past before they were drawn.

SiporaPDF is a fork of [SumatraPDF](https://www.sumatrapdfreader.org/), based on the SumatraPDF 3.6.1 release and the
fixes made since on its 3.6 maintenance branch. SiporaPDF adds key performance enhancements and brings its libraries
up to date, highlights are: **vastly faster pre-caching of pages, enhanced 4K support, printers' spread view, Kindle
KF8, JPEG XL and RAR 5 support, security enhancements, no ads or telemetry.** Forked originally for the author's
professional requirements, released as a non-commercial project to help anyone else working at speed with large and
complex publications.

SiporaPDF is named after the tropical island off the west coast of Sumatra and specifically the Sipora flying
squirrel which makes its home there clinging on to survival thanks to its speed and agility, as users of this app
likely do as well.

## What is different from SumatraPDF

The full list is in [CHANGELOG.md](CHANGELOG.md). In short:

**Reading long documents**

- A vastly larger page cache with warm-up: while you read, SiporaPDF draws the pages around you in advance, mostly in the
  direction you are moving, and keeps them in memory within limits that leave room for other programs.
- A cache map on the toolbar shows which pages are ready to appear instantly.
- Idle recovery frees memory gradually when you leave SiporaPDF idle, and warm-up rebuilds the cache fast when you
  return.
- Missed-page tracking: pages you scroll past before they have been drawn are listed, so you can go back to them
  (`Ctrl + Shift + M`). A page that is still being drawn shows a plain placeholder.
- Spread overview (`Ctrl + 9`): the whole document as a grid of two-page spreads.
- Fast scrolling: `Shift` + mouse wheel scrolls several times faster when there is nothing to scroll sideways.
- UI scale: a larger or smaller interface, set automatically on 4K screens.

**Start page and history**

- Your place in each document is saved as you read, so a crash or power cut no longer loses it.
- Each document on the start page shows its last view, the page as you left it. Tiles can be pinned or dragged into
  your own order. **Clear history** asks whether pinned documents go too, and **Save history** turns the history off.
- Presentation mode shows two facing pages when the document is in facing or book view.
- `Ctrl + V` opens a file copied in File Explorer or a pasted file path, and the taskbar button offers **New window**
  and **Open file...**.

**Formats**

- RAR 5 comic books, JPEG XL images and HEIC photos.
- Kindle books: KF8 books (`.azw3`, and the KF8 part of Kindle `.mobi` files), including fixed-layout books, open
  with their own styling, fonts, table of contents and links. Unencrypted Print Replica books (`.azw4`) and Kindle
  Create print replica files (`.kpf`) open as their PDF.
- CHM help files open in the built-in offline renderer by default. The Windows browser engine is still available
  as a setting.

**Security and maintenance**

- MuPDF 1.28.7, up from 1.27.0, with updated versions of FreeType, HarfBuzz, libjpeg-turbo, libwebp, OpenJPEG,
  Little CMS, Brotli, zlib and the other libraries it uses.
- Security fixes from SumatraPDF's development branch and from the libraries' own maintainers, ported back to the
  3.6 code, together with further hardening of the document, archive and image readers.

**Privacy**

- No update checks, no crash-report uploads and no usage statistics. See [Privacy](docs/md/Privacy.md).

## Download

Download SiporaPDF from the [Releases page](https://github.com/BartlettCJ/SiporaPDF/releases). Each release has:

- an **installer**, which installs SiporaPDF for all users of the computer (Windows asks for administrator
  permission) and lists it under **Open with** and in **Settings > Apps > Default apps** for the file types it reads.
  To install it for your Windows account only, without administrator rights, open **Options** and untick **Install
  for all users**;
- a **portable ZIP**: unpack it anywhere and run `SiporaPDF.exe`;
- the **source code** for that release, and a file of SHA-256 checksums.

The installer and program are not code-signed, so Windows SmartScreen may warn you the first time you run them. You
can check that a download is genuine by comparing its SHA-256 checksum with the one published for the release:

```powershell
Get-FileHash -Algorithm SHA256 .\SiporaPDF-vX.XXX-64-install.exe
```

SiporaPDF does not check for updates. To hear about new versions, watch the repository's releases on GitHub.

## Using SiporaPDF beside SumatraPDF

SiporaPDF has its own program name (`SiporaPDF.exe`), installation folder, settings folder and Windows
registration, so the two viewers do not share or overwrite anything.

- The installer adds SiporaPDF as a choice for the file types it reads, but does not change your default apps. To
  make it your PDF viewer, choose it in **Settings > Apps > Default apps** in Windows. Windows lists it there only
  for an installation for all users; see [Set as default PDF viewer](docs/md/Set-as-default-PDF-viewer.md) for the
  other cases.
- Settings are kept in `%LOCALAPPDATA%\SiporaPDF\SiporaPDF-settings.txt`. When a `SiporaPDF-settings.txt` file sits
  beside `SiporaPDF.exe`, as in a portable copy, the settings stay in that folder instead.
- The settings format is the same as SumatraPDF's, so you can start from a copy of your SumatraPDF settings file,
  renamed to `SiporaPDF-settings.txt`.
- Uninstalling SiporaPDF removes only the files and registry entries it created, after checking that they belong to
  its own installation. Your SiporaPDF settings are kept.

## Manual

The manual is built into SiporaPDF: press `F1` or choose **Help > Manual**. It opens from your computer and needs no
internet connection. Its Markdown sources are in [docs/md](docs/md/index.md).

## Building from source

SiporaPDF builds with Visual Studio 2022 (the "Desktop development with C++" workload, MSVC v143) and the Windows
SDK; releases are built with the Windows 11 SDK 10.0.26100.0. From a Developer Command Prompt for VS 2022, in the
repository root:

```bat
msbuild vs2022\SumatraPDF.sln /t:SumatraPDF;SumatraPDF-dll;test_util /p:Configuration=Release /p:Platform=x64 /m
out\rel64\test_util.exe
```

This builds the portable viewer (`out\rel64\SiporaPDF.exe`), the installer (`out\rel64\SiporaPDF-vX.XXX-64-install.exe`)
and the unit tests. The Visual Studio projects keep their SumatraPDF names to make upstream changes easier to merge.
To rebuild the built-in manual after editing `docs/md`, see [Build system](docs/md/Build-system.md).

[CONTRIBUTING.md](CONTRIBUTING.md) explains how the fork's changes are organised.

## Reporting problems

Bug reports and suggestions are welcome in the [issue tracker](https://github.com/BartlettCJ/SiporaPDF/issues).
Please include the version from **Help > About** and, if a document is involved, a small example that you are happy
to share. Security problems should be reported privately: see [SECURITY.md](SECURITY.md).

## Licence

SiporaPDF is free software, distributed under the same terms as SumatraPDF:

- Most of the code is under the [GNU General Public License, version 3](COPYING).
- The code in `src/utils` and `src/mui` is under the [Simplified BSD licence](COPYING.BSD).
- MuPDF is under the GNU Affero General Public License, version 3 or later ([mupdf/COPYING](mupdf/COPYING)), and
  section 13 of the AGPL applies to the combined program.
- The other libraries keep their own licences, listed in
  [sipora/THIRD-PARTY-NOTICES.md](sipora/THIRD-PARTY-NOTICES.md) with their full texts in
  [sipora/licenses](sipora/licenses). The same notices are built into the program under **Help > About > Open-source
  notices**.

The SiporaPDF icon and About banner are licensed under Creative Commons Attribution 4.0. If you publish your own version of SiporaPDF,
please give it its own name and icon, so that people can tell the two apart and know where to send their bug
reports. [sipora/branding/LICENSE.md](sipora/branding/LICENSE.md) explains both.

## Credits

SiporaPDF exists mostly because of the work of others.

- **SumatraPDF** is the work of Krzysztof Kowalczyk, Simon Bünzli and many other contributors, since 2006. Its
  design, its interface and almost all of its code are theirs. See the [SumatraPDF authors](AUTHORS) and the
  [SumatraPDF website](https://www.sumatrapdfreader.org/).
- **MuPDF**, by Artifex Software and its contributors, reads and draws PDF, XPS, EPUB and other documents. See
  [mupdf/CONTRIBUTORS](mupdf/CONTRIBUTORS).
- **The libraries** SiporaPDF is built with, among them FreeType, HarfBuzz, libjpeg-turbo, libwebp, OpenJPEG,
  Little CMS, DjVuLibre, CHMLib, unarr, libarchive, jxldec, dav1d, Brotli, bzip2 and zlib, are the work of their own
  authors, credited in [sipora/THIRD-PARTY-NOTICES.md](sipora/THIRD-PARTY-NOTICES.md). This software is based in
  part on the work of the Independent JPEG Group.
- **The translators** who translated SumatraPDF's interface into many languages, listed in
  [docs/TRANSLATORS](docs/TRANSLATORS), and the icon designers credited in [AUTHORS](AUTHORS).

SiporaPDF's performance and usability enhancements are by [Chris Bartlett](https://bartlettcj.github.io/).
