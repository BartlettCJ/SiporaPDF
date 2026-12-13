# Supported document formats

SiporaPDF supports the following document types:

- PDF (.pdf)
- eBook formats:
    - unencrypted EPUB (.epub)
    - MOBI (.mobi and un-encrypted .azw)
    - Kindle KF8 books (.azw3, and the KF8 part of .mobi and .azw files), including fixed-layout books
    - Unencrypted Kindle Print Replica (.azw4), displayed as PDF
    - Kindle Create print replica files (.kpf), displayed as PDF. Reflowable Kindle Create books (KFX) are not supported.
    - FictionBook (.fb2, .fb2z, .zfb2)
    - .pdb (Palm DOC format)
    - .tcr
- comic book files: .cbz, .cbr, .cbt, .cb7
- archive files (.7z, .rar, .tar, .zip) with images. RAR support includes unencrypted RAR 5 and many older RAR formats. Entries that span several volumes require extraction first.
- DjVu (.djv, .djvu)
- Microsoft Compiled HTML Help (.chm)
- XPS (.xps, .oxps, .xod)
- images (.jpg, .png, .gif, .webp, .tiff, .tga, .j2k, .bmp, .dib, .avif, .jxl)

JPEG XL (.jxl) images display the first frame, including for animated files.

Kindle books protected by DRM cannot be opened.

An external [Ghostscript](https://ghostscript.com/) installation enables PostScript (.ps, .eps) and PJL (Printer Job Language) support. The x64 viewer includes an AVIF decoder.

You can [set SiporaPDF as the default viewer](Set-as-default-PDF-viewer.md) for these file types.

## Opening documents

- **File > Open** (`Ctrl + O`), or drop files on the SiporaPDF window.
- Paste with `Ctrl + V` or `Shift + Insert`. Files copied in File Explorer open as if they had been dropped. Copied
  text opens too when every line is the full path of a file: `C:\Books\novel.epub`, the same path in double quotes, as
  File Explorer's **Copy as path** gives it, a network path such as `\\server\share\report.pdf`, or a `file:` URL such
  as `file:///C:/Books/My%20novel.epub`. Up to 20 paths can be pasted at once, one per line. If the clipboard holds
  anything else, nothing opens and a short message says so. In the Find and page boxes the two keys paste text as
  usual.
- Right-click SiporaPDF's taskbar button and choose **Open file...** (installed copies). The documents you choose
  open as double-clicked ones do: in the SiporaPDF already running, unless both `ReuseInstance` and tabs are turned
  off. **New window** in the same menu opens another window with the start page, or starts SiporaPDF if it is not
  running.

A document opened by dropping or pasting replaces the start page, or opens in a new tab when a document is already
open (in a new window when tabs are turned off).
