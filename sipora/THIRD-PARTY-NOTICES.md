# SiporaPDF third-party notices

This index and its adjacent `licenses/` directory cover the Release x64 viewer, viewer DLL, PDF search filter and PDF preview handler. The inventory follows the Visual Studio project references, compiled sources and assembly inputs. Versions come from the vendored sources and `ext/versions.txt`.

## SiporaPDF and SumatraPDF

SiporaPDF is derived from SumatraPDF. Most viewer code is under GPL version 3. The Simplified BSD licence covers the SumatraPDF utility and MUI code where their file headers specify it. MuPDF is under AGPL version 3 or later. GPLv3 §13 and AGPLv3 §13 govern the combination. See the [SumatraPDF authors](licenses/Authors.txt), [translators](licenses/Translators.txt), [GPLv3](licenses/GPL-3.0.txt), [Simplified BSD licence](licenses/BSD-SumatraPDF.txt) and [AGPLv3](licenses/AGPL-3.0.txt).

This software uses CHMLib and unarr under the GNU Lesser General Public License. Their terms and source notices appear below.

This software is based in part on the work of the Independent JPEG Group.

Portions of this software are copyright © 2026 The FreeType Project (www.freetype.org). All rights reserved.

## Libraries and compiled code

| Source | Component and version | Licence | Files |
| --- | --- | --- | --- |
| `src/utils` | SumatraPDF utilities, bundled with 3.6.2, including Unicode UTF-8 conversion code | Simplified BSD, Unicode redistribution notice | [BSD](licenses/BSD-SumatraPDF.txt), [authors](licenses/Authors.txt), [Unicode](licenses/Unicode-UTF8.txt) |
| `src/mui` | SumatraPDF MUI, bundled with 3.6.2 | Simplified BSD | [BSD](licenses/BSD-SumatraPDF.txt), [authors](licenses/Authors.txt) |
| `mupdf` | MuPDF 1.28.7, including embedded code attributions | AGPL-3.0-or-later and the terms in the included code notices | [AGPLv3](licenses/AGPL-3.0.txt), [contributors](licenses/MuPDF-contributors.txt), [code notices](licenses/MuPDF-code-notices.txt) |
| `ext/mupdf_load_system_font.c` | SumatraPDF Windows system-font hook, built into MuPDF | The source file has no separate licence header. The accompanying attribution records its provenance. | [Attribution](licenses/MuPDF-resource-attribution.txt), [AGPLv3 for MuPDF](licenses/AGPL-3.0.txt) |
| `ext/CHMLib` | CHMLib 0.40a, including its LZX decoder | LGPL-2.1-or-later for CHMLib. GPL-2.0-or-later with a CHMLib distribution exemption for LZX, as stated in its header. | [LGPLv2.1](licenses/LGPL-2.1.txt), [GPLv2](licenses/GPL-2.0.txt), [source notices](licenses/CHMLib-source-notices.txt) |
| `ext/brotli` | Brotli 1.2.1 | MIT | [Licence](licenses/Brotli.txt) |
| `ext/bzip2` | bzip2 1.0.8 | bzip2 licence | [Licence](licenses/bzip2.txt) |
| `ext/darkmodelib` | Darkmodelib 0.47.0, snapshot `57cc10c819d17c47b6afd295b424153082144193` | MPL-2.0 and MIT | [MPLv2](licenses/darkmodelib-MPL.md), [MIT](licenses/darkmodelib-MIT.md), [derivative notices](licenses/darkmodelib-derivative-notices.txt) |
| `ext/dav1d` | dav1d 1.5.5 with SumatraPDF build adaptations | BSD-2-Clause, ISC for x86inc | [Licence](licenses/dav1d.txt), [patent notice](licenses/dav1d-patents.txt), [x86inc](licenses/dav1d-SIMD.txt) |
| `ext/extract` | Extract, Artifex snapshot `8750ac39c30a0d65119b426b5a491c5b8e8bf674` | AGPL-3.0 | [Source notice](licenses/Extract-source-notice.txt), [AGPLv3](licenses/AGPL-3.0.txt) |
| `ext/freetype` | FreeType 2.14.3 | FreeType License or GPL-2.0-or-later, with X Window System-style code in the hash table and drivers. FreeType attribution is given above. | [Licensing overview](licenses/FreeType-licences.txt), [FTL](licenses/FreeType-FTL.txt), [GPLv2](licenses/GPL-2.0.txt), [hash and driver notices](licenses/FreeType-driver-notices.txt) |
| `ext/gumbo-parser` | Artifex Gumbo 0.10.1, SumatraPDF amalgamation | Apache-2.0 | [Licence](licenses/Gumbo-Apache-2.0.txt) |
| `ext/harfbuzz` | HarfBuzz 13.0.1 | Old MIT | [Licence](licenses/HarfBuzz.txt) |
| `ext/jbig2dec` | jbig2dec 0.20, Artifex snapshot `dc15c39bbbddc90f79c14563d2eb5a794106be8f` | AGPL-3.0-or-later | [Source grant](licenses/jbig2dec-notice.txt), [AGPLv3](licenses/AGPL-3.0.txt) |
| `ext/jxldec` | jxldec snapshot `664a760e3b1bf9c4e32f054d11a4a38807ca418d` | MIT, with Apache-2.0 for the jxl-oxide port and BSD-3-Clause for libjxl tables | [Copyright and terms](licenses/jxldec.txt) |
| `ext/lcms2` | Little CMS 2.19.1, multithreaded Artifex variant | MIT | [Copyright and contributors](licenses/LittleCMS.txt), [MIT licence](licenses/LittleCMS-MIT.txt) |
| `ext/libarchive` | libarchive 3.8.11, RAR 5 reader | BSD-2-Clause, UC Regents three-clause terms for file flags, and CC0-1.0 for BLAKE2 | [Copyright and terms](licenses/libarchive.txt) |
| `ext/libdjvu` | DjVuLibre 3.5.28, master snapshot dated 2025-12-25 | GPL-2.0-or-later | [Copyright and grant](licenses/DjVuLibre.txt), [GPLv2](licenses/GPL-2.0.txt) |
| `ext/heicdec` | heicdec, snapshot `8f1de636dc5e3deb5b3d805e36781f193242a78e`, a C port of imazen/heic | AGPL-3.0 or commercial. SiporaPDF uses AGPL-3.0. | [AGPLv3](licenses/AGPL-3.0.txt), [source and patent notices](licenses/heicdec-notices.txt) |
| `ext/libjpeg-turbo` | libjpeg-turbo 3.2.1, IJG v8 API | IJG, zlib for SIMD, Modified BSD for other upstream components | [IJG](licenses/libjpeg-IJG.txt), [libjpeg-turbo](licenses/libjpeg-turbo.txt), [SIMD](licenses/libjpeg-turbo-SIMD.txt) |
| `ext/libwebp` | libwebp 1.6.0 | BSD-3-Clause | [Licence](licenses/libwebp.txt), [patent grant](licenses/libwebp-patents.txt) |
| `ext/lzma` | 7-Zip LZMA SDK 9.22 beta | Public domain | [SDK notice](licenses/LZMA-SDK.txt) |
| `ext/mujs` | MuJS Artifex snapshot `2c61a7bed7e7625c03c6e82e644a711ac4471c1e`, with 1.3.8 in the vendored header. SiporaPDF disables PDF JavaScript. | ISC-style licence | [Licence](licenses/MuJS.txt) |
| `ext/openjpeg` | OpenJPEG 2.5.4, post-release Artifex snapshot `957029eb875eee1118743f200cb86da9d8289de2` | BSD-2-Clause | [Licence](licenses/OpenJPEG.txt) |
| `ext/synctex` | SyncTeX 1.21, as declared by `synctex_version.h` | MIT | [Licence](licenses/SyncTeX.txt) |
| `ext/unarr` | unarr, vendored trunk snapshot, version unspecified, with bundled 7-Zip PPMd code | LGPL-3.0, with public-domain exceptions identified by AUTHORS | [LGPLv3](licenses/LGPL-3.0.txt), [GPLv3](licenses/GPL-3.0.txt), [authors and exceptions](licenses/unarr-authors.txt) |
| `ext/zlib` | zlib 1.3.2 | zlib licence | [Licence](licenses/zlib.txt) |
| `packages/Microsoft.Web.WebView2.1.0.992.28` | Microsoft WebView2 static loader 1.0.992.28 | BSD-3-Clause-style Microsoft licence | [Licence](licenses/WebView2Loader.txt) |

## Embedded MuPDF resources

| Source | Component and version | Licence | Files |
| --- | --- | --- | --- |
| `mupdf/resources/cmaps` | Adobe CMap resources, versions vary by map | BSD-3-Clause-style Adobe terms | [Copyright and terms](licenses/Adobe-CMaps.txt) |
| `mupdf/resources/icc` | Seven Artifex ICC profiles, format versions 2.1.0 and 4.2.0 | The profiles identify Artifex as copyright holder. The supplied source and profile metadata give no separate profile licence. | [Attribution](licenses/MuPDF-resource-attribution.txt) |
| `mupdf/resources/fonts/droid` | Droid Sans Fallback Full, font version unspecified | Apache-2.0 | [Notice and licence](licenses/Droid-fonts.txt) |
| `mupdf/resources/fonts/noto` | Noto Emoji 1.05 uh, Music 2.000, Sans Math 2.001, Sans Symbols 2.001, Sans Symbols 2 2.003 and Serif 2.004 | SIL OFL 1.1 | [OFL](licenses/Noto-OFL.txt), [font attributions](licenses/MuPDF-font-attribution.txt) |
| `mupdf/resources/fonts/sil` | Charis SIL CFF fonts, version 001.001 in the embedded font metadata | SIL OFL 1.1 | [OFL](licenses/Charis-SIL-OFL.txt), [font attributions](licenses/MuPDF-font-attribution.txt) |
| `mupdf/resources/fonts/urw` | URW Nimbus 1.00, Dingbats and Standard Symbols PS 2.00 | SIL OFL 1.1 | [OFL](licenses/URW-OFL.txt), [font attributions](licenses/MuPDF-font-attribution.txt) |
