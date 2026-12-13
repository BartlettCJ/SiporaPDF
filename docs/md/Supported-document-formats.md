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
