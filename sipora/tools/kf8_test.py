"""Synthetic Kindle test material and checks for the KF8 and Kindle Create readers.

    python kf8_test.py build OUT             write fixtures into the new folder OUT
    python kf8_test.py dump FILE...          print the KF8 structure of MOBI/AZW3 files
    python kf8_test.py check VIEWER OUT      headless open/render checks of the fixtures in OUT
    python kf8_test.py sweep VIEWER OUT      malformed-file sweep built from the fixtures in OUT
    python kf8_test.py crafted OUT [--small] write books and packages crafted against the work and memory limits
    python kf8_test.py limits VIEWER OUT     open each crafted file; check that it finishes quickly in bounded memory

`build` writes small EPUB sources, compiles them with kindlegen (bundled with Kindle Previewer 3, found under
%LOCALAPPDATA%) into joint MOBI6+KF8 files, splits each into a KF8-only .azw3, and adds DRM-flagged copies and
synthetic Kindle Create packages (.kpf). Everything it writes is generated; no user documents are read.

`check` and `sweep` run the viewer with -render in a fresh -appdata profile and read the log lines it prints.

`crafted` writes synthetic files that drove the earlier reader into quadratic work or huge allocations: long runs of
"kindle:" with no URL end, link targets behind 64 KiB of unterminated tags, many links into one of thousands of
parts, CNCX strings of 1 MB named by every index entry, short links that expand twelvefold, fragments inserted far
from any tag, a deflate bomb in a Kindle Create package, a package with 65,534 entries, and a renamed package with a
large manifest. `--small` writes scaled-down copies that are safe to open with a reader that lacks the limits.
`limits` runs them in a job object with a memory cap, so a reader without limits fails instead of exhausting memory.
"""

import argparse
import ctypes
import io
import json
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zipfile
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE = HERE.parent.parent
KINDLEGEN = Path(os.environ.get("LOCALAPPDATA", "")) / "Amazon" / "Kindle Previewer 3" / "lib" / "fc" / "bin" / "kindlegen.exe"
SERIF_OTF = SOURCE / "mupdf" / "resources" / "fonts" / "noto" / "NotoSerif-Regular.otf"
WINDOWS_TTF = Path(os.environ.get("WINDIR", r"C:\Windows")) / "Fonts" / "comic.ttf"
EOF_RECORD = b"\xe9\x8e\r\n"

# ---------------------------------------------------------------------------------------------------------------
# PDB and KF8 structure


def pdb_records(data):
    n = struct.unpack_from(">H", data, 76)[0]
    offs = [struct.unpack_from(">I", data, 78 + 8 * i)[0] for i in range(n)] + [len(data)]
    return [data[offs[i]:offs[i + 1]] for i in range(n)]


def pdb_build(name, recs, type_creator=b"BOOKMOBI"):
    header = bytearray(78)
    header[:len(name)] = name[:31]
    struct.pack_into(">HH", header, 32, 0, 0)
    header[60:68] = type_creator
    struct.pack_into(">IIH", header, 68, len(recs) * 2 - 1, 0, len(recs))
    table = bytearray()
    offset = 78 + 8 * len(recs) + 2
    for i, r in enumerate(recs):
        table += struct.pack(">IB3s", offset, 0, (2 * i).to_bytes(3, "big"))
        offset += len(r)
    return bytes(header) + bytes(table) + b"\0\0" + b"".join(recs)


def u32(rec, off):
    return struct.unpack_from(">I", rec, off)[0] if off + 4 <= len(rec) else None


def exth_items(rec0):
    """List of (type, value bytes, offset of the item) of the EXTH block in a MOBI header record."""
    hlen = u32(rec0, 20)
    p = 16 + hlen
    if rec0[p:p + 4] != b"EXTH":
        return []
    count = u32(rec0, p + 8)
    q, out = p + 12, []
    for _ in range(count):
        t, ln = struct.unpack_from(">II", rec0, q)
        out.append((t, rec0[q + 8:q + ln], q))
        q += ln
    return out


def exth_dict(rec0):
    out = {}
    for t, v, _ in exth_items(rec0):
        out.setdefault(t, []).append(v)
    return out


def kf8_base(recs):
    """Record number of the KF8 header, or None."""
    if u32(recs[0], 36) == 8:
        return 0
    ex = exth_dict(recs[0])
    if 121 in ex:
        b = struct.unpack(">I", ex[121][0])[0]
        if 0 < b < len(recs) and recs[b - 1][:8] == b"BOUNDARY":
            return b
    return None


def strip_trailers(rec, flags):
    n = len(rec)
    f = flags >> 1
    while f:
        if f & 1:
            v = 0
            for b in rec[n - 4:n]:
                if b & 0x80:
                    v = 0
                v = (v << 7) | (b & 0x7F)
            n -= v
        f >>= 1
    if flags & 1:
        n -= (rec[n - 1] & 3) + 1
    return rec[:n]


def palmdoc(src):
    out = bytearray()
    i = 0
    while i < len(src):
        c = src[i]
        i += 1
        if 1 <= c <= 8:
            out += src[i:i + c]
            i += c
        elif c < 0x80:
            out.append(c)
        elif c >= 0xC0:
            out += bytes([32, c ^ 0x80])
        else:
            c2 = (c << 8) | src[i]
            i += 1
            d, n = (c2 >> 3) & 0x7FF, (c2 & 7) + 3
            for _ in range(n):
                out.append(out[-d])
    return bytes(out)


def kf8_text(recs, base):
    r0 = recs[base]
    comp, _, _, nrec = struct.unpack_from(">HHIH", r0, 0)
    flags = struct.unpack_from(">H", r0, 0xF2)[0]
    parts = [strip_trailers(recs[base + i], flags) for i in range(1, nrec + 1)]
    if comp == 1:
        return b"".join(parts)
    if comp == 2:
        return b"".join(palmdoc(p) for p in parts)
    return None  # HUFF/CDIC is not decoded here


def vwi(data, pos):
    """Forward variable-width integer: the byte with the high bit set ends it."""
    value = 0
    start = pos
    while True:
        b = data[pos]
        pos += 1
        value = (value << 7) | (b & 0x7F)
        if b & 0x80:
            return value, pos - start


def read_index(recs, first):
    """Entries [(name, {tag: [values]})] and CNCX strings {offset: bytes} of the index starting at record `first`."""
    hdr = recs[first]
    assert hdr[:4] == b"INDX"
    hlen, count, nctoc = u32(hdr, 4), u32(hdr, 24), u32(hdr, 52)
    assert hdr[hlen:hlen + 4] == b"TAGX"
    tagx_len, cb_count = u32(hdr, hlen + 4), u32(hdr, hlen + 8)
    tags = [tuple(hdr[hlen + 12 + 4 * i:hlen + 16 + 4 * i]) for i in range((tagx_len - 12) // 4)]
    cncx = {}
    for j in range(nctoc):
        data = recs[first + count + 1 + j]
        off = 0
        while off < len(data) and data[off]:
            ln, used = vwi(data, off)
            cncx[j * 0x10000 + off] = data[off + used:off + used + ln]
            off += used + ln
    entries = []
    for k in range(1, count + 1):
        rec = recs[first + k]
        start, n = u32(rec, 20), u32(rec, 24)
        pos = [struct.unpack_from(">H", rec, start + 4 + 2 * j)[0] for j in range(n)] + [start]
        for j in range(n):
            p, end = pos[j], pos[j + 1]
            name = rec[p + 1:p + 1 + rec[p]]
            q = p + 1 + rec[p]
            cbytes = rec[q:q + cb_count]
            q += cb_count
            heads, ci = [], 0
            for tag, per, mask, endflag in tags:
                if endflag:
                    ci += 1
                    continue
                v = cbytes[ci] & mask
                if not v:
                    continue
                if v == mask and bin(mask).count("1") > 1:
                    nbytes, used = vwi(rec, q)
                    q += used
                    heads.append((tag, None, nbytes, per))
                else:
                    while not mask & 1:
                        mask >>= 1
                        v >>= 1
                    heads.append((tag, v, None, per))
            values = {}
            for tag, nvals, nbytes, per in heads:
                vals = []
                if nvals is not None:
                    for _ in range(nvals * per):
                        x, used = vwi(rec, q)
                        q += used
                        vals.append(x)
                else:
                    total = 0
                    while total < nbytes:
                        x, used = vwi(rec, q)
                        q += used
                        total += used
                        vals.append(x)
                values[tag] = vals
            entries.append((name, values))
    return entries, cncx


def describe(path):
    data = Path(path).read_bytes()
    recs = pdb_records(data)
    base = kf8_base(recs)
    out = {"records": len(recs), "kf8_base": base}
    if base is None:
        return out
    r0 = recs[base]
    field = lambda off: u32(r0, off)
    out.update(compression=struct.unpack_from(">H", r0, 0)[0], text_records=struct.unpack_from(">H", r0, 8)[0],
               fdst=field(0xC0), frag=field(0xF8), skel=field(0xFC), ncx=field(0xF4), guide=field(0x104),
               first_resource=field(0x6C), fixed=exth_dict(r0).get(122, [b""])[0].decode())
    skel, _ = read_index(recs, base + out["skel"])
    frag, fcncx = read_index(recs, base + out["frag"])
    out["skeletons"] = [(n.decode(), v[1][0], v[6]) for n, v in skel]
    out["fragments"] = [(int(n), fcncx.get(v[2][0], b"?").decode(), v[3][0], v[4][0], v[6]) for n, v in frag]
    if out["ncx"] < len(recs) - base:
        ncx, ncncx = read_index(recs, base + out["ncx"])
        out["ncx_entries"] = [(ncncx.get(v.get(3, [0])[0], b"?").decode("utf-8", "replace"), v.get(4, [0])[0],
                               v.get(21, [None])[0], v.get(6)) for _, v in ncx]
    text = kf8_text(recs, base)
    if text is not None:
        fd = recs[base + out["fdst"]] if out["fdst"] < len(recs) - base else b""
        if fd[:4] == b"FDST":
            n = u32(fd, 8)
            out["flows"] = [struct.unpack_from(">II", fd, 12 + 8 * i) for i in range(n)]
        else:
            out["flows"] = [(0, len(text))]
        out["text_length"] = len(text)
    return out


# ---------------------------------------------------------------------------------------------------------------
# EPUB sources


CONTAINER = ('<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">'
             '<rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/>'
             '</rootfiles></container>')


def image(kind, size, color, label=""):
    from PIL import Image, ImageDraw
    img = Image.new("RGB", size, color)
    d = ImageDraw.Draw(img)
    w, h = size
    for i in range(0, w, max(1, w // 12)):
        d.line([(i, 0), (w - i, h)], fill=(255 - color[0], 255 - color[1], 255 - color[2]), width=2)
    if label:
        d.rectangle([w // 10, h // 10, w // 10 + 8 * len(label) + 12, h // 10 + 24], fill=(255, 255, 255))
        d.text((w // 10 + 6, h // 10 + 6), label, fill=(0, 0, 0))
    buf = io.BytesIO()
    if kind == "gif":
        img.convert("P").save(buf, "GIF")
    elif kind == "png":
        img.save(buf, "PNG")
    else:
        img.save(buf, "JPEG", quality=85)
    return buf.getvalue()


def xhtml(title, body, head_extra="", css=True, lang="en"):
    head = f"<title>{title}</title>"
    if css:
        head += '<link rel="stylesheet" type="text/css" href="style.css"/>'
    return ('<?xml version="1.0" encoding="utf-8"?><!DOCTYPE html>'
            f'<html xmlns="http://www.w3.org/1999/xhtml" xml:lang="{lang}"><head>{head}{head_extra}</head>'
            f'<body>{body}</body></html>')


def ncx_doc(points):
    def nav(items, counter):
        out = ""
        for title, src, children in items:
            counter[0] += 1
            out += (f'<navPoint id="n{counter[0]}" playOrder="{counter[0]}"><navLabel><text>{title}</text></navLabel>'
                    f'<content src="{src}"/>{nav(children, counter)}</navPoint>')
        return out
    return ('<?xml version="1.0" encoding="utf-8"?><ncx xmlns="http://www.daisy.org/z3986/2005/ncx/" version="2005-1">'
            '<head><meta name="dtb:uid" content="synthetic-kf8"/></head><docTitle><text>Fixture</text></docTitle>'
            f'<navMap>{nav(points, [0])}</navMap></ncx>')


def opf_doc(title, manifest, spine, extra_meta="", spine_attrs=""):
    items = "".join(f'<item id="{i}" href="{h}" media-type="{m}"/>' for i, h, m in manifest)
    refs = "".join(f'<itemref idref="{i}"/>' for i in spine)
    return ('<?xml version="1.0" encoding="utf-8"?><package xmlns="http://www.idpf.org/2007/opf" version="2.0" '
            'unique-identifier="uid"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/" '
            'xmlns:opf="http://www.idpf.org/2007/opf">'
            f'<dc:title>{title}</dc:title><dc:language>en</dc:language><dc:creator>Fixture Author</dc:creator>'
            '<dc:identifier id="uid">synthetic-kf8</dc:identifier><meta name="cover" content="cover"/>'
            f'{extra_meta}</metadata><manifest>{items}'
            '<item id="ncx" href="toc.ncx" media-type="application/x-dtbncx+xml"/></manifest>'
            f'<spine toc="ncx"{spine_attrs}>{refs}</spine></package>')


def write_epub(path, files, opf, ncx):
    with zipfile.ZipFile(path, "w") as z:
        z.writestr(zipfile.ZipInfo("mimetype"), "application/epub+zip", compress_type=zipfile.ZIP_STORED)
        z.writestr("META-INF/container.xml", CONTAINER, compress_type=zipfile.ZIP_DEFLATED)
        z.writestr("OEBPS/content.opf", opf, compress_type=zipfile.ZIP_DEFLATED)
        z.writestr("OEBPS/toc.ncx", ncx, compress_type=zipfile.ZIP_DEFLATED)
        for name, data in files.items():
            z.writestr("OEBPS/" + name, data, compress_type=zipfile.ZIP_DEFLATED)


MEDIA = {"css": "text/css", "xhtml": "application/xhtml+xml", "jpg": "image/jpeg", "png": "image/png",
         "gif": "image/gif", "svg": "image/svg+xml", "otf": "application/vnd.ms-opentype", "ttf": "application/x-font-ttf"}


def manifest_of(files):
    return [(Path(n).stem.replace(".", "-") + "-" + Path(n).suffix[1:], n, MEDIA[Path(n).suffix[1:]]) for n in files]


def epub_reflow(path):
    css = ('@font-face { font-family: "Fixture Hand"; src: url(hand.ttf); }\n'
           '@font-face { font-family: "Fixture Serif"; src: url(serif.otf); }\n'
           'body { font-family: "Fixture Serif", serif; }\n'
           'h1 { font-family: "Fixture Hand", sans-serif; color: #803030; text-align: center; page-break-before: always; }\n'
           'h2 { color: #205080; }\n'
           'p.indent { text-indent: 2em; margin: 0 0 0.4em 0; }\n'
           '.box { border: 2px solid #205080; padding: 0.5em; background-color: #e8eef8; }\n'
           'table { border-collapse: collapse; } td { border: 1px solid #999999; padding: 4px; }\n'
           '.kf8only { color: #c00000; }\n'
           '@media amzn-kf8 { .kf8only { color: #008000; font-weight: bold; } }\n'
           '@media amzn-mobi { .kf8only { color: #c00000; } }\n')
    ch1 = xhtml("One", '<h1 id="c1">Chapter one</h1>'
                '<p class="indent">First paragraph with <a href="ch2.xhtml#target">a link to the target in chapter two</a> '
                'and <a href="#s1b">a link to section 1b</a>.</p>'
                '<p class="kf8only">This line is green and bold when the KF8 style sheet is applied.</p>'
                '<div class="box">A styled box with a blue border.</div>'
                '<p><img src="photo.jpg" alt="JPEG"/> <img src="badge.png" alt="PNG"/> <img src="anim.gif" alt="GIF"/></p>'
                '<table><tr><td>a1</td><td>b1</td></tr><tr><td>a2</td><td>b2</td></tr></table>'
                '<ul><li>first item</li><li>second item</li></ul>'
                '<h2 id="s1b">Section 1b</h2><p class="indent">Text of section 1b.</p>')
    long_body = '<h1 id="c2">Chapter two</h1>'
    for s in range(1, 4):
        long_body += f'<h2 id="s2-{s}">Section 2.{s}</h2>'
        for t in range(1, 3):
            long_body += f'<h3 id="s2-{s}-{t}">Subsection 2.{s}.{t}</h3>'
            long_body += "".join(f'<p class="indent">Paragraph {s}.{t}.{i} of chapter two, long enough to fill the '
                                 'line and to make the chapter split into several fragments.</p>' for i in range(1, 60))
    long_body += '<p id="target">Link target paragraph. <a href="ch1.xhtml#c1">Back to chapter one.</a></p>'
    ch2 = xhtml("Two", long_body)
    ch3 = xhtml("Three", '<h1 id="c3">Chapter three</h1>'
                '<style type="text/css">.inline { color: #a05000; } @media amzn-kf8 { .inline { font-style: italic; } }</style>'
                '<p class="inline">Inline style: brown, and italic under KF8.</p>'
                '<p>Japanese: 日本語のテキスト。Arabic: <span dir="rtl">النص العربي</span>. Greek: Ελληνικά.</p>'
                '<p><img src="drawing.svg" alt="SVG drawing"/></p>')
    svg = ('<?xml version="1.0" encoding="utf-8"?><svg xmlns="http://www.w3.org/2000/svg" width="200" height="100" '
           'viewBox="0 0 200 100"><rect x="5" y="5" width="190" height="90" fill="#ffd040" stroke="#000"/>'
           '<circle cx="100" cy="50" r="30" fill="#4060c0"/></svg>')
    files = {"style.css": css, "ch1.xhtml": ch1, "ch2.xhtml": ch2, "ch3.xhtml": ch3,
             "photo.jpg": image("jpg", (240, 160), (40, 120, 200), "JPEG"),
             "badge.png": image("png", (160, 100), (30, 160, 60), "PNG"),
             "anim.gif": image("gif", (120, 80), (200, 40, 40), "GIF"),
             "drawing.svg": svg, "cover.jpg": image("jpg", (600, 800), (90, 60, 30), "COVER"),
             "serif.otf": SERIF_OTF.read_bytes(), "hand.ttf": WINDOWS_TTF.read_bytes()}
    manifest = manifest_of(files)
    manifest = [("cover" if h == "cover.jpg" else i, h, m) for i, h, m in manifest]
    opf = opf_doc("Reflowable fixture", manifest, ["ch1-xhtml", "ch2-xhtml", "ch3-xhtml"])
    ncx = ncx_doc([("Chapter one", "ch1.xhtml#c1", [("Section 1b", "ch1.xhtml#s1b", [])]),
                   ("Chapter two", "ch2.xhtml#c2",
                    [(f"Section 2.{s}", f"ch2.xhtml#s2-{s}",
                      [(f"Subsection 2.{s}.{t}", f"ch2.xhtml#s2-{s}-{t}", []) for t in (1, 2)]) for s in (1, 2, 3)]),
                   ("Chapter three", "ch3.xhtml#c3", [])])
    write_epub(path, files, opf, ncx)


def epub_fixed(path, kind):
    files, spine, points = {}, [], []
    pages = {"children": 3, "comic": 4, "noviewport": 2, "rtl": 2}[kind]
    for i in range(1, pages + 1):
        color = [(200, 60, 60), (60, 160, 60), (60, 60, 200), (160, 140, 40)][i - 1]
        files[f"p{i}.jpg"] = image("jpg", (600, 800), color, f"PAGE {i} IMAGE")
        body = (f'<div style="position:absolute;top:0;left:0;width:600px;height:800px">'
                f'<img src="p{i}.jpg" style="width:600px;height:800px"/></div>')
        if kind != "comic":
            body += (f'<div style="position:absolute;top:300px;left:60px;width:480px;font-size:40px;color:#ffffff;'
                     f'background-color:#000000">Live text on page {i}</div>')
        viewport = "" if kind == "noviewport" else '<meta name="viewport" content="width=600, height=800"/>'
        files[f"p{i}.xhtml"] = xhtml(f"Page {i}", body, viewport, css=False)
        spine.append(f"p{i}-xhtml")
        points.append((f"Page {i}", f"p{i}.xhtml", []))
    files["cover.jpg"] = image("jpg", (600, 800), (90, 90, 90), "COVER")
    manifest = manifest_of(files)
    manifest = [("cover" if h == "cover.jpg" else i, h, m) for i, h, m in manifest]
    meta = ('<meta name="fixed-layout" content="true"/><meta name="original-resolution" content="600x800"/>'
            f'<meta name="book-type" content="{"comic" if kind == "comic" else "children"}"/>'
            '<meta name="orientation-lock" content="portrait"/>')
    spine_attrs = ' page-progression-direction="rtl"' if kind == "rtl" else ""
    write_epub(path, files, opf_doc(f"Fixed {kind} fixture", manifest, spine, meta, spine_attrs), ncx_doc(points))


def kindlegen(src, out, comp):
    log = out.with_suffix(".kindlegen.log")
    with open(log, "wb") as f:
        r = subprocess.run([str(KINDLEGEN), str(src), comp, "-dont_append_source", "-o", out.name],
                           stdout=f, stderr=subprocess.STDOUT, timeout=600)
    if r.returncode not in (0, 1) or not out.exists():
        raise SystemExit(f"kindlegen failed for {src.name} ({r.returncode}), see {log}")
    # kindlegen writes next to the source
    return out


def split_joint(data):
    """KF8-only book from a joint MOBI6+KF8 file: the KF8 records followed by the shared resources."""
    recs = pdb_records(data)
    base = kf8_base(recs)
    assert base, "not a joint file"
    end = base
    while end < len(recs) and recs[end] != EOF_RECORD and recs[end][:8] != b"BOUNDARY":
        end += 1
    kf8 = recs[base:end]
    first_res = u32(recs[0], 0x6C)
    resources = recs[first_res:base - 1]
    header = bytearray(kf8[0])
    struct.pack_into(">I", header, 0x6C, len(kf8))
    return pdb_build(b"split-kf8", [bytes(header)] + kf8[1:] + resources + [EOF_RECORD])


def with_header_field(data, record, offset, fmt, value):
    recs = pdb_records(data)
    rec = bytearray(recs[record])
    struct.pack_into(fmt, rec, offset, value)
    recs[record] = bytes(rec)
    return pdb_build(data[:31].rstrip(b"\0"), recs, data[60:68])


def tiny_pdf(pages=2):
    objs = [b"<< /Type /Catalog /Pages 2 0 R >>",
            b"<< /Type /Pages /Kids [" + b" ".join(b"%d 0 R" % (3 + 2 * i) for i in range(pages)) +
            b"] /Count %d >>" % pages]
    for i in range(pages):
        content = b"BT /F1 36 Tf 72 700 Td (Print page %d) Tj ET" % (i + 1)
        objs.append(b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Contents %d 0 R "
                    b"/Resources << /Font << /F1 << /Type /Font /Subtype /Type1 /BaseFont /Helvetica >> >> >> >>"
                    % (4 + 2 * i))
        objs.append(b"<< /Length %d >>\nstream\n" % len(content) + content + b"\nendstream")
    out = bytearray(b"%PDF-1.5\n")
    offsets = []
    for i, o in enumerate(objs, 1):
        offsets.append(len(out))
        out += b"%d 0 obj\n" % i + o + b"\nendobj\n"
    xref = len(out)
    out += b"xref\n0 %d\n0000000000 65535 f \n" % (len(objs) + 1)
    out += b"".join(b"%010d 00000 n \n" % o for o in offsets)
    out += b"trailer\n<< /Size %d /Root 1 0 R >>\nstartxref\n%d\n%%%%EOF\n" % (len(objs) + 1, xref)
    return bytes(out)


def kpf(entries):
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w") as z:
        for name, data in entries:
            z.writestr(name, data, compress_type=zipfile.ZIP_DEFLATED)
    return buf.getvalue()


MANIFEST = (b'AmazonYJManifest\ndigital_content_manifest::{\n  version:1,\n  storage_type:"localSqlLiteDB",\n'
            b'  digital_content_name:"book.kdf"\n}\n')
SQLITE = b"SQLite format 3\x00" + bytes(84)


def build(out):
    out.mkdir(parents=True)
    src = out / "src"
    src.mkdir()
    epub_reflow(src / "reflow.epub")
    for kind in ("children", "comic", "noviewport", "rtl"):
        epub_fixed(src / f"fixed-{kind}.epub", kind)
    jobs = [("reflow.epub", "reflow-c0.mobi", "-c0"), ("reflow.epub", "reflow-c1.mobi", "-c1"),
            ("reflow.epub", "reflow-c2.mobi", "-c2")]
    jobs += [(f"fixed-{k}.epub", f"fixed-{k}.mobi", "-c1") for k in ("children", "comic", "noviewport", "rtl")]
    for epub, name, comp in jobs:
        kindlegen(src / epub, src / name, comp)
        joint = (src / name).read_bytes()
        (out / name).write_bytes(joint)
        (out / name.replace(".mobi", ".azw3")).write_bytes(split_joint(joint))
    # Encrypted copies: the PalmDOC encryption field, and a DRM offset in the MOBI header.
    azw3 = (out / "reflow-c1.azw3").read_bytes()
    joint = (out / "reflow-c1.mobi").read_bytes()
    (out / "drm-encrypted.azw3").write_bytes(with_header_field(azw3, 0, 12, ">H", 2))
    (out / "drm-offset.azw3").write_bytes(with_header_field(azw3, 0, 0xA8, ">I", 0x100))
    (out / "drm-encrypted-joint.mobi").write_bytes(with_header_field(joint, 0, 12, ">H", 2))
    # Kindle Create packages.
    pdf = tiny_pdf(2)
    (out / "replica.pdf").write_bytes(pdf)
    (out / "kpf-pdf.kpf").write_bytes(kpf([("resources/book.kdf", SQLITE), ("resources/ManifestFile", MANIFEST),
                                           ("resources/res/rsrc8", pdf), ("book.kcb", b"{}")]))
    (out / "kpf-pdf-other-name.kpf").write_bytes(kpf([("resources/ManifestFile", MANIFEST),
                                                      ("resources/res/rsrc1", b"\x89PNG\r\n\x1a\n" + bytes(32)),
                                                      ("resources/res/rsrcZ", pdf),
                                                      ("resources/book.kdf", SQLITE)]))
    (out / "kpf-pdf-renamed.zip").write_bytes((out / "kpf-pdf.kpf").read_bytes())
    (out / "kpf-reflowable.kpf").write_bytes(kpf([("resources/book.kdf", SQLITE), ("resources/ManifestFile", MANIFEST),
                                                 ("resources/res/rsrc1", b"\xff\xd8\xff\xe0" + bytes(64))]))
    (out / "kpf-not-kindle.kpf").write_bytes(kpf([("resources/res/rsrc8", pdf)]))
    summary = {}
    for p in sorted(out.glob("*.azw3")) + sorted(out.glob("*.mobi")):
        if p.name.startswith("drm-"):
            continue
        d = describe(p)
        summary[p.name] = {k: d[k] for k in ("kf8_base", "compression", "fixed") if k in d}
        summary[p.name]["parts"] = len(d.get("skeletons", []))
        summary[p.name]["fragments"] = len(d.get("fragments", []))
        summary[p.name]["toc"] = len(d.get("ncx_entries", []))
        summary[p.name]["flows"] = len(d.get("flows", [])) if "flows" in d else None
    (out / "expected.json").write_text(json.dumps(summary, indent=1), encoding="utf-8")
    print(json.dumps(summary, indent=1))


# ---------------------------------------------------------------------------------------------------------------
# Running the viewer


class PROCESS_MEMORY_COUNTERS(ctypes.Structure):
    _fields_ = [("cb", ctypes.c_ulong), ("PageFaultCount", ctypes.c_ulong), ("PeakWorkingSetSize", ctypes.c_size_t),
                ("WorkingSetSize", ctypes.c_size_t), ("QuotaPeakPagedPoolUsage", ctypes.c_size_t),
                ("QuotaPagedPoolUsage", ctypes.c_size_t), ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t),
                ("QuotaNonPagedPoolUsage", ctypes.c_size_t), ("PagefileUsage", ctypes.c_size_t),
                ("PeakPagefileUsage", ctypes.c_size_t)]


def peak_memory(handle):
    pmc = PROCESS_MEMORY_COUNTERS()
    pmc.cb = ctypes.sizeof(pmc)
    ok = ctypes.windll.psapi.GetProcessMemoryInfo(ctypes.c_void_p(int(handle)), ctypes.byref(pmc), pmc.cb)
    return (pmc.PeakWorkingSetSize, pmc.PeakPagefileUsage) if ok else (0, 0)


class IO_COUNTERS(ctypes.Structure):
    _fields_ = [(n, ctypes.c_ulonglong) for n in ("ReadOps", "WriteOps", "OtherOps", "Read", "Write", "Other")]


class JOBOBJECT_BASIC_LIMIT_INFORMATION(ctypes.Structure):
    _fields_ = [("PerProcessUserTimeLimit", ctypes.c_longlong), ("PerJobUserTimeLimit", ctypes.c_longlong),
                ("LimitFlags", ctypes.c_ulong), ("MinimumWorkingSetSize", ctypes.c_size_t),
                ("MaximumWorkingSetSize", ctypes.c_size_t), ("ActiveProcessLimit", ctypes.c_ulong),
                ("Affinity", ctypes.c_size_t), ("PriorityClass", ctypes.c_ulong), ("SchedulingClass", ctypes.c_ulong)]


class JOBOBJECT_EXTENDED_LIMIT_INFORMATION(ctypes.Structure):
    _fields_ = [("BasicLimitInformation", JOBOBJECT_BASIC_LIMIT_INFORMATION), ("IoInfo", IO_COUNTERS),
                ("ProcessMemoryLimit", ctypes.c_size_t), ("JobMemoryLimit", ctypes.c_size_t),
                ("PeakProcessMemoryUsed", ctypes.c_size_t), ("PeakJobMemoryUsed", ctypes.c_size_t)]


def limit_memory(proc, limit):
    """Put proc in a job that caps its committed memory and kills it when the job handle closes; returns the
    job handle, to be closed after the process ends."""
    k32 = ctypes.windll.kernel32
    k32.CreateJobObjectW.restype = ctypes.c_void_p
    job = k32.CreateJobObjectW(None, None)
    info = JOBOBJECT_EXTENDED_LIMIT_INFORMATION()
    info.BasicLimitInformation.LimitFlags = 0x100 | 0x2000  # process memory, kill on job close
    info.ProcessMemoryLimit = limit
    ok = job and k32.SetInformationJobObject(ctypes.c_void_p(job), 9, ctypes.byref(info), ctypes.sizeof(info))
    ok = ok and k32.AssignProcessToJobObject(ctypes.c_void_p(job), ctypes.c_void_p(int(proc._handle)))
    if not ok:
        proc.kill()
        raise SystemExit("cannot limit the memory of the viewer")
    return job


def run_viewer(viewer, path, page, profile, timeout=60, memory_limit=None):
    """(status, stdout, log text, peak working set, peak commit, seconds); status is ok/crash/hang.

    The viewer prints its log lines on standard output, so the log text is the output. With memory_limit, the
    viewer's committed memory is capped at that many bytes."""
    cmd = [str(viewer), "-appdata", str(profile), "-restrict", "-zoom", "1", "-render", str(page), str(path)]
    t0 = time.monotonic()
    proc = subprocess.Popen(cmd, cwd=viewer.parent, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            creationflags=subprocess.CREATE_NO_WINDOW)
    job = limit_memory(proc, memory_limit) if memory_limit else None
    try:
        stdout, _ = proc.communicate(timeout=timeout)
        status = "ok" if proc.returncode == 0 else f"crash(0x{proc.returncode & 0xFFFFFFFF:08x})"
    except subprocess.TimeoutExpired:
        proc.kill()
        stdout, _ = proc.communicate()
        status = "hang"
    seconds = time.monotonic() - t0
    ws, commit = peak_memory(proc._handle)
    if job:
        ctypes.windll.kernel32.CloseHandle(ctypes.c_void_p(job))
    text = stdout.decode("utf-8", "replace")
    return status, text, text, ws, commit, seconds


def page_count(stdout):
    marker = "(document has "
    i = stdout.find(marker)
    return int(stdout[i + len(marker):stdout.index(" pages", i)]) if i >= 0 else None


def check(viewer, out):
    profile = Path(tempfile.mkdtemp(prefix="sipora-kf8-check-"))
    (profile / "SiporaPDF-settings.txt").write_text("RestoreSession = false\n", encoding="utf-8")
    failures, rows = [], []

    def run(name, page=999999, path=None):
        st, so, lg, ws, cm, sec = run_viewer(viewer, path or out / name, page, profile)
        return st, so, lg, ws, cm, sec

    def expect(name, ok, detail):
        rows.append(f"{'PASS' if ok else 'FAIL'}  {name}: {detail}")
        if not ok:
            failures.append(name)

    counts = {}
    for p in sorted(out.glob("*.azw3")) + sorted(out.glob("*.mobi")):
        st, so, lg, ws, cm, sec = run(p.name)
        n = page_count(so)
        kf8 = "kf8: opened" in lg
        drm = p.name.startswith("drm-")
        if drm:
            expect(p.name, st == "ok" and "failed to create engine" in so and "DRM" in lg,
                   f"{st}, rejected={'failed to create engine' in so}, reason logged={'DRM' in lg}")
            continue
        counts[p.name] = n
        st1, so1, *_ = run(p.name, 1)
        stl, sol, *_ = run(p.name, n or 1)
        ok = st == "ok" and kf8 and n and "rendering page 1" in so1 and "failed to" not in so1 + sol
        expect(p.name, ok, f"{st}, kf8 path={kf8}, pages={n}, peak working set {ws // 2**20} MB, {sec:.2f}s")
    for stem in ("reflow-c0", "reflow-c1", "reflow-c2", "fixed-children", "fixed-comic", "fixed-noviewport",
                 "fixed-rtl"):
        a, b = counts.get(stem + ".azw3"), counts.get(stem + ".mobi")
        expect(stem, a is not None and a == b, f"KF8-only pages {a}, joint pages {b}")
    for stem in ("reflow-c1", "reflow-c2"):
        expect(stem + " vs c0", counts.get(stem + ".azw3") == counts.get("reflow-c0.azw3"), "same page count")
    for fixed in ("fixed-children", "fixed-noviewport", "fixed-rtl"):
        expect(fixed + " page count", counts.get(fixed + ".azw3") in (2, 3), f"{counts.get(fixed + '.azw3')} pages")
    for name, pages in (("kpf-pdf.kpf", 2), ("kpf-pdf-other-name.kpf", 2), ("kpf-pdf-renamed.zip", 2)):
        st, so, lg, *_ = run(name)
        expect(name, st == "ok" and page_count(so) == pages, f"{st}, pages={page_count(so)}")
    st, so, lg, *_ = run("kpf-reflowable.kpf")
    expect("kpf-reflowable.kpf", st == "ok" and "failed to create engine" in so and "KFX" in lg,
           f"{st}, rejected={'failed to create engine' in so}, reason logged={'KFX' in lg}")
    st, so, lg, *_ = run("kpf-not-kindle.kpf")
    expect("kpf-not-kindle.kpf", st == "ok" and "failed to create engine" in so, f"{st}")
    print("\n".join(rows))
    print(f"{len(rows) - len(failures)}/{len(rows)} checks passed")
    shutil.rmtree(profile, ignore_errors=True)
    return not failures


# ---------------------------------------------------------------------------------------------------------------
# Malformed-file sweep

INTERESTING32 = [0, 1, 2, 0x7F, 0x80, 0xFF, 0x100, 0x7FFF, 0x8000, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000,
                 0xFFFFFFFE, 0xFFFFFFFF]
INTERESTING16 = [0, 1, 2, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF]


def record_offsets(data):
    n = struct.unpack_from(">H", data, 76)[0]
    return [struct.unpack_from(">I", data, 78 + 8 * i)[0] for i in range(n)]


def structure_targets(data):
    """(label, absolute offset, field size) of structural fields worth corrupting."""
    recs = pdb_records(data)
    offs = record_offsets(data)
    targets = [("pdb-count", 76, 2)] + [(f"pdb-offset{i}", 78 + 8 * i, 4) for i in range(len(recs))]
    base = kf8_base(recs)
    headers = [0] + ([base] if base else [])
    for h in headers:
        for off in (0, 4, 8, 12, 20, 36, 0x6C, 0x70, 0x74, 0x80, 0xA8, 0xC0, 0xC4, 0xF0, 0xF4, 0xF8, 0xFC, 0x100,
                    0x104):
            targets.append((f"hdr{h}+{off:#x}", offs[h] + off, 2 if off in (0, 8, 12) else 4))
        for t, _, q in exth_items(recs[h]):
            targets.append((f"exth{h}-{t}-len", offs[h] + q + 4, 4))
            targets.append((f"exth{h}-{t}-val", offs[h] + q + 8, 4))
    for i, r in enumerate(recs):
        if r[:4] == b"INDX":
            for off in range(4, 60, 4):
                targets.append((f"indx{i}+{off}", offs[i] + off, 4))
            hlen = u32(r, 4) or 0
            if r[hlen:hlen + 4] == b"TAGX":
                targets += [(f"tagx{i}-len", offs[i] + hlen + 4, 4), (f"tagx{i}-cb", offs[i] + hlen + 8, 4)]
                for k in range(hlen + 12, min(len(r), hlen + (u32(r, hlen + 4) or 0)), 1):
                    targets.append((f"tagx{i}-byte{k}", offs[i] + k, 1))
            idxt = u32(r, 20) or 0
            if r[idxt:idxt + 4] == b"IDXT":
                for k in range(min(u32(r, 24) or 0, 64)):
                    targets.append((f"idxt{i}-{k}", offs[i] + idxt + 4 + 2 * k, 2))
                for k in range(u32(r, 4) or 0, min(idxt, len(r))):
                    targets.append((f"entry{i}-byte{k}", offs[i] + k, 1))
        elif r[:4] == b"FDST":
            for off in range(4, min(len(r), 12 + 8 * 4), 4):
                targets.append((f"fdst{i}+{off}", offs[i] + off, 4))
        elif r[:4] == b"FONT":
            for off in range(4, 24, 4):
                targets.append((f"font{i}+{off}", offs[i] + off, 4))
        elif r[:8] == b"BOUNDARY":
            targets.append((f"boundary{i}", offs[i], 4))
    return targets


def mutants(name, data, rng, count):
    """Yield (label, bytes) mutations of a Kindle book."""
    targets = structure_targets(data)
    recs = pdb_records(data)
    offs = record_offsets(data) + [len(data)]
    for _ in range(count):
        kind = rng.random()
        out = bytearray(data)
        if kind < 0.12:
            cut = rng.randrange(1, len(data))
            yield f"truncate{cut}", bytes(out[:cut])
            continue
        if kind < 0.72:
            label, off, size = rng.choice(targets)
            if size == 1:
                out[off] = rng.randrange(256)
            elif size == 2:
                struct.pack_into(">H", out, off, rng.choice(INTERESTING16 + [rng.randrange(0x10000)]))
            else:
                v = rng.choice(INTERESTING32 + [len(recs), len(recs) + 1, len(data), rng.randrange(1 << 32)])
                struct.pack_into(">I", out, off, v)
            yield f"field-{label}", bytes(out)
            continue
        i = rng.randrange(len(recs))
        start, end = offs[i], offs[i + 1]
        if end <= start:
            continue
        flips = rng.randint(1, 8)
        for _ in range(flips):
            p = rng.randrange(start, end)
            out[p] ^= 1 << rng.randrange(8)
        yield f"flip-rec{i}x{flips}", bytes(out)


def font_bomb(data):
    """Replace the first FONT record with a small zlib stream that inflates far beyond its declared size."""
    recs = pdb_records(data)
    for i, r in enumerate(recs):
        if r[:4] == b"FONT":
            payload = zlib.compress(bytes(256 * 2**20), 9)
            variants = []
            for declared, flags, xor_len in ((256 * 2**20, 1, 0), (1000, 1, 0), (0x7FFFFFFF, 3, 0x7FFFFFF0),
                                             (290000, 2, 64)):
                rec = struct.pack(">4sIIIII", b"FONT", declared, flags, 24, xor_len, 24 + len(payload)) + payload
                rec += bytes(16)
                copy = list(recs)
                copy[i] = rec
                variants.append((f"font-bomb-{declared}-{flags}", pdb_build(b"bomb", copy, data[60:68])))
            return variants
    return []


def kpf_mutants(data, rng, count):
    for _ in range(count):
        out = bytearray(data)
        if rng.random() < 0.3:
            yield "kpf-truncate", bytes(out[:rng.randrange(1, len(data))])
            continue
        # Corrupt the central directory or a local header more often than file data.
        cd = data.rfind(b"PK\x01\x02")
        region = (cd, len(data)) if rng.random() < 0.6 and cd > 0 else (0, len(data))
        for _ in range(rng.randint(1, 6)):
            p = rng.randrange(*region)
            out[p] = rng.randrange(256)
        yield "kpf-flip", bytes(out)


def sweep(viewer, out, per_seed, seed):
    rng = random.Random(seed)
    work = Path(tempfile.mkdtemp(prefix="sipora-kf8-sweep-"))
    profile = work / "profile"
    profile.mkdir()
    (profile / "SiporaPDF-settings.txt").write_text("RestoreSession = false\n", encoding="utf-8")
    keep = out / "sweep-failures"
    seeds = ["reflow-c1.azw3", "reflow-c1.mobi", "reflow-c2.azw3", "reflow-c0.mobi", "fixed-children.azw3",
             "fixed-noviewport.mobi", "fixed-comic.azw3"]
    cases = []
    for s in seeds:
        data = (out / s).read_bytes()
        cases += [(s, label, m) for label, m in mutants(s, data, rng, per_seed)]
    cases += [("reflow-c1.azw3", label, m) for label, m in font_bomb((out / "reflow-c1.azw3").read_bytes())]
    for s in ("kpf-pdf.kpf", "kpf-reflowable.kpf"):
        cases += [(s, label, m) for label, m in kpf_mutants((out / s).read_bytes(), rng, per_seed // 4)]
    stats, bad, max_ws, max_commit, max_sec = {}, [], 0, 0, 0.0
    for n, (s, label, m) in enumerate(cases):
        path = work / (f"m{n:05d}" + Path(s).suffix)
        path.write_bytes(m)
        st, so, lg, ws, cm, sec = run_viewer(viewer, path, 1, profile, timeout=30)
        outcome = "opened" if "rendering page 1" in so and "failed to" not in so else "rejected"
        if "kf8: opened" in lg:
            outcome += "-kf8"
        elif "kf8: conversion failed" in lg:
            outcome += "-fallback"
        if st != "ok" or cm > 512 * 2**20:
            keep.mkdir(exist_ok=True)
            shutil.copyfile(path, keep / path.name)
            bad.append(f"{path.name} from {s} {label}: {st}, peak commit {cm // 2**20} MB, {sec:.1f}s")
            outcome = st if st != "ok" else "memory"
        stats[outcome] = stats.get(outcome, 0) + 1
        max_ws, max_commit, max_sec = max(max_ws, ws), max(max_commit, cm), max(max_sec, sec)
        path.unlink()
        if n % 50 == 0:
            print(f"{n}/{len(cases)} {stats}", flush=True)
    print(f"{len(cases)} mutated files: {stats}")
    print(f"largest peak working set {max_ws // 2**20} MB, largest peak commit {max_commit // 2**20} MB, "
          f"slowest run {max_sec:.1f}s")
    for b in bad:
        print("PROBLEM:", b)
    shutil.rmtree(work, ignore_errors=True)
    return not bad


# ---------------------------------------------------------------------------------------------------------------
# Crafted files for the work and memory limits

NONE32 = 0xFFFFFFFF
SKEL_TAGS = [(1, 1, 0x01), (6, 2, 0x02)]
FRAG_TAGS = [(2, 1, 0x01), (3, 1, 0x02), (4, 1, 0x04), (6, 2, 0x08)]
NCX_TAGS = [(1, 1, 0x01), (3, 1, 0x02), (6, 2, 0x04)]
PART_HEAD = b'<html><head><title>t</title></head><body aid="0">'
PART_TAIL = b"</body></html>"


def vwi_bytes(v):
    out = [v & 0x7F]
    v >>= 7
    while v:
        out.append(v & 0x7F)
        v >>= 7
    out.reverse()
    out[-1] |= 0x80
    return bytes(out)


def base32(v, width=10):
    digits = "0123456789ABCDEFGHIJKLMNOPQRSTUV"
    s = ""
    while v:
        s, v = digits[v % 32] + s, v // 32
    return s.rjust(width, "0").encode()


def cncx_record(string):
    """CNCX record holding one string, at offset 0."""
    return vwi_bytes(len(string)) + string


def index_records(tags, entries, cncx=()):
    """Header, data and CNCX records of an index. tags: (tag, values per entry, control byte mask);
    entries: (name, {tag: [values]}) with each tag's values per entry."""
    tagx = b"TAGX" + struct.pack(">II", 12 + 4 * (len(tags) + 1), 1)
    tagx += b"".join(struct.pack(">4B", t, n, m, 0) for t, n, m in tags) + bytes([0, 0, 0, 1])
    records, body, offsets = [], bytearray(), []

    def flush():
        idxt = 28 + len(body)
        rec = b"INDX" + struct.pack(">I", 28) + bytes(12) + struct.pack(">II", idxt, len(offsets))
        records.append(rec + bytes(body) + b"IDXT" + b"".join(struct.pack(">H", o) for o in offsets))
        body.clear()
        offsets.clear()

    for name, values in entries:
        cb, vals = 0, b""
        for t, n, m in tags:
            if t in values:
                cb |= m
                vals += b"".join(vwi_bytes(v) for v in values[t])
        if offsets and 28 + len(body) > 0xFF00:
            flush()
        offsets.append(28 + len(body))
        body += bytes([len(name)]) + name + bytes([cb]) + vals
    flush()
    header = bytearray(56)
    header[:4] = b"INDX"
    struct.pack_into(">I", header, 4, 56)
    struct.pack_into(">I", header, 24, len(records))
    struct.pack_into(">I", header, 52, len(cncx))
    return [bytes(header) + tagx] + records + list(cncx)


def mobi_header(text_len, text_records, version, fields, exth=b""):
    hdr = bytearray(16 + 264)
    struct.pack_into(">HHIHHHH", hdr, 0, 1, 0, text_len, text_records, 4096, 0, 0)
    hdr[16:20] = b"MOBI"
    struct.pack_into(">II", hdr, 20, 264, 2)
    values = {0x1C: 65001, 0x24: version, 0x6C: NONE32, 0x70: NONE32, 0x80: 0x40 if exth else 0, 0xA8: NONE32,
              0xC0: NONE32, 0xF4: NONE32, 0xF8: NONE32, 0xFC: NONE32}
    values.update(fields)
    for off, v in values.items():
        struct.pack_into(">I", hdr, off, v)
    name = b"crafted"
    struct.pack_into(">II", hdr, 0x54, len(hdr) + len(exth), len(name))
    return bytes(hdr) + exth + name + bytes(5)


def crafted_book(text, skeletons, fragments, frag_cncx=(), ncx=None, ncx_cncx=()):
    """Joint MOBI6+KF8 book. skeletons: (fragment count, position, length); fragments: (insert position, selector
    CNCX offset or None, length); ncx: (name, {tag: [values]}). The MOBI6 part is one short paragraph, so a
    fallback to the MOBI reader is cheap and shows one page."""
    mobi6 = b"<html><body><p>MOBI6 text of a crafted book</p></body></html>"
    chunks = [text[i:i + 65536] for i in range(0, len(text), 65536)]
    skel = index_records(SKEL_TAGS, [(b"SKEL%010d" % i, {1: [n], 6: [pos, ln]})
                                     for i, (n, pos, ln) in enumerate(skeletons)])
    frag = index_records(FRAG_TAGS, [(b"%010d" % ins, {3: [0], 4: [k], 6: [0, ln], **({2: [sel]} if sel is not None else {})})
                                     for k, (ins, sel, ln) in enumerate(fragments)], frag_cncx)
    toc = index_records(NCX_TAGS, ncx, ncx_cncx) if ncx else []
    k_skel = 1 + len(chunks)
    k_frag = k_skel + len(skel)
    k_ncx = k_frag + len(frag) if toc else NONE32
    kf8 = mobi_header(len(text), len(chunks), 8, {0xF4: k_ncx, 0xF8: k_frag, 0xFC: k_skel})
    boundary = 3
    exth = b"EXTH" + struct.pack(">II", 24, 1) + struct.pack(">III", 121, 12, boundary)
    recs = [mobi_header(len(mobi6), 1, 6, {}, exth), mobi6, b"BOUNDARY", kf8] + chunks + skel + frag + toc
    return pdb_build(b"crafted", recs + [EOF_RECORD])


def one_part_book(content, ncx=None, ncx_cncx=(), extra_fragments=(), frag_cncx=None):
    """One part: the skeleton PART_HEAD + PART_TAIL with content inserted after the body tag. A link to offset X of
    fragment 0 lands at offset len(PART_HEAD) + X of the part."""
    skel = PART_HEAD + PART_TAIL
    frag_cncx = frag_cncx or [cncx_record(b"P-//*[@aid='0']")]
    fragments = [(len(PART_HEAD), 0, len(content))] + list(extra_fragments)
    return crafted_book(skel + content, [(1, 0, len(skel))], fragments, frag_cncx, ncx, ncx_cncx)


def pos_link(off, fid=0):
    return b"kindle:pos:fid:" + base32(fid, 4) + b":off:" + base32(off)


def deflate_raw(data):
    c = zlib.compressobj(9, zlib.DEFLATED, -15)
    return c.compress(data) + c.flush()


def deflate_zeros(prefix, size):
    """Raw deflate stream and CRC of prefix followed by zeros, size bytes in all, without holding them."""
    c = zlib.compressobj(9, zlib.DEFLATED, -15)
    out, crc = [c.compress(prefix)], zlib.crc32(prefix)
    zeros = bytes(1 << 20)
    left = size - len(prefix)
    while left:
        n = min(left, len(zeros))
        block = zeros if n == len(zeros) else zeros[:n]
        out.append(c.compress(block))
        crc = zlib.crc32(block, crc)
        left -= n
    out.append(c.flush())
    return b"".join(out), crc


def zip_members(members, aliases=0):
    """ZIP of deflated members (name, raw deflate data, crc, size); with aliases, the central directory also lists
    that many entries that share the last member's data."""
    out, cd = bytearray(), []
    for name, comp, crc, size in members:
        cd.append((name, crc, len(comp), size, len(out)))
        out += struct.pack("<IHHHHHIIIHH", 0x04034B50, 20, 0, 8, 0, 0, crc, len(comp), size, len(name), 0)
        out += name + comp
    cd += [(b"resources/alias%05d" % i,) + cd[-1][1:] for i in range(aliases)]
    cd_off = len(out)
    for name, crc, csize, size, off in cd:
        out += struct.pack("<IHHHHHHIIIHHHHHII", 0x02014B50, 20, 20, 0, 8, 0, 0, crc, csize, size, len(name), 0, 0,
                           0, 0, 0, off) + name
    out += struct.pack("<IHHHHIIH", 0x06054B50, 0, 0, len(cd), len(cd), len(out) - cd_off, cd_off, 0)
    return bytes(out)


def member(name, data):
    return name, deflate_raw(data), zlib.crc32(data), len(data)


def crafted(out, small):
    """Write the crafted files into the new folder out. small: scaled-down copies that a reader without the limits
    opens in seconds and a few hundred MB."""
    out.mkdir(parents=True)
    head = len(PART_HEAD)
    # Long runs of URLs are put in comments: the reader rewrites URLs there too, and MuPDF does not lay them out,
    # so opening time measures the reader rather than the layout of a huge chapter.

    # M1: "kindle:" over and over with no URL terminator
    n = 48 * 1024 if small else 2 * 1024 * 1024
    (out / "m1-url-scan.mobi").write_bytes(one_part_book(b"<p>x</p><!-- " + b"kindle:" * n + b" -->"))

    # M2: link targets just after 64 KiB of start tags that never end, from links and from the NCX
    target = 3 + 65536
    links = 3 if small else 2000
    content = b"<p>" + b"<a" * 32768 + b"x" * 65536 + b"</p><!-- "
    content += b"".join(b'<a href="' + pos_link(target) + b'">l</a>' for _ in range(links)) + b" -->"
    ncx = [(b"%04d" % i, {3: [0], 6: [0, target]}) for i in range(links if small else 65536)]
    (out / "m2-target-scan.mobi").write_bytes(one_part_book(content, ncx, [cncx_record(b"entry")]))

    # M3: links and NCX entries into the last of thousands of parts (MuPDF's cost per chapter grows faster than the
    # number of parts, so the part count stays moderate)
    parts = 4096 if small else 8192
    links = 400 * 1000 if small else 2 * 1000 * 1000
    small_part = b"<html><body><p>x</p></body></html>"
    skel0 = PART_HEAD + PART_TAIL
    last = len(skel0) + len(b"<!-- -->") + 35 * links + len(small_part) * (parts - 2)
    content = b"<!-- " + b"".join(pos_link(last + 3 - head) + b" " for _ in range(links)) + b"-->"
    text = skel0 + content + small_part * (parts - 1)
    skeletons = [(1, 0, len(skel0))]
    pos = len(skel0) + len(content)
    for _ in range(parts - 1):
        skeletons.append((0, pos, len(small_part)))
        pos += len(small_part)
    assert skeletons[-1][1] == last
    ncx = [(b"%05d" % i, {1: [last + 3], 3: [0]}) for i in range(65536)]
    (out / "m3-part-scan.mobi").write_bytes(
        crafted_book(text, skeletons, [(head, 0, len(content))], [cncx_record(b"P-//*[@aid='0']")], ncx,
                     [cncx_record(b"x")]))

    # M4: one CNCX string of about 1 MB named by every fragment selector and every NCX label
    entries = 64 if small else 65535
    big = 1024 * 1024 - 8
    selector = cncx_record(b"P-//*[@aid='" + b"a" * (big - 14) + b"']")
    label = cncx_record(b'"' * big)
    extra = [(head + 1 + i, 0, 0) for i in range(entries)]
    ncx = [(b"%05d" % i, {3: [0], 6: [0, 0]}) for i in range(entries + 1)]
    (out / "m4-cncx-copies.mobi").write_bytes(one_part_book(b"<p>x</p>", ncx, [label], extra, [selector]))

    # M5: short links to an element with a 256-byte id, each rewritten to about 270 bytes
    links = 300 * 1000 if small else 1000 * 1000
    content = b'<p id="' + b"i" * 256 + b'">x</p><!-- ' + b"kindle:pos:fid:0:off:0 " * links + b"-->"
    (out / "m5-output.mobi").write_bytes(one_part_book(content))

    # L1: 65,536 empty fragments inserted at the end of a part that ends in 128 KiB of text, so that the tag check
    # scans 64 KiB each time and nothing is moved
    skel = PART_HEAD + b"x" * 131072
    fragments = [(len(skel), 0, 0)] * 65536
    (out / "l1-inside-tag.mobi").write_bytes(
        crafted_book(skel, [(65536, 0, len(skel))], fragments, [cncx_record(b"P-//*[@aid='0']")]))

    # L2: a deflate bomb that looks like the print PDF
    size = 256 * 2**20 if small else 1000 * 2**20
    comp, crc = deflate_zeros(b"%PDF-1.4\n", size)
    (out / "l2-pdf-bomb.kpf").write_bytes(
        zip_members([member(b"resources/ManifestFile", MANIFEST), (b"resources/res/rsrc8", comp, crc, size)]))

    # L3: a renamed package whose manifest inflates to 255 MiB
    comp, crc = deflate_zeros(b"AmazonYJManifest\n", 255 * 2**20)
    (out / "l3-large-manifest.zip").write_bytes(
        zip_members([(b"resources/ManifestFile", comp, crc, 255 * 2**20), member(b"resources/book.kdf", SQLITE)]))

    # L4: 65,534 central directory entries that share one 64 KiB member that is not a PDF
    data = random.Random(4).randbytes(64 * 1024)
    (out / "l4-many-entries.kpf").write_bytes(
        zip_members([member(b"resources/ManifestFile", MANIFEST), member(b"resources/res/rsrc0", data)],
                    aliases=1000 if small else 65532))
    for p in sorted(out.iterdir()):
        print(f"{p.name}: {p.stat().st_size:,} bytes")


def limits(viewer, out, max_seconds, max_commit_mb):
    """Open every crafted file in out; each must end without a crash or hang, within max_seconds and with at most
    max_commit_mb of committed memory. The viewer runs with a memory cap of 4 GB."""
    profile = Path(tempfile.mkdtemp(prefix="sipora-kf8-limits-"))
    (profile / "SiporaPDF-settings.txt").write_text("RestoreSession = false\n", encoding="utf-8")
    failures = []
    for p in sorted(out.iterdir()):
        st, so, lg, ws, cm, sec = run_viewer(viewer, p, 1, profile, timeout=max(120, 2 * max_seconds),
                                             memory_limit=4 * 2**30)
        if "kf8: opened" in lg:
            how = "opened through KF8"
        elif "kf8: conversion failed" in lg:
            how = "KF8 refused (" + lg.split("kf8: conversion failed: ", 1)[1].splitlines()[0] + "), MOBI fallback"
        elif "kpf:" in lg:
            how = "kpf: " + lg.split("kpf: ", 1)[1].splitlines()[0].replace(str(p), p.name)
        else:
            how = "other"
        how += ", rendered" if "rendering page 1" in so and "failed to" not in so else ", not rendered"
        ok = st == "ok" and sec <= max_seconds and cm <= max_commit_mb * 2**20
        print(f"{'PASS' if ok else 'FAIL'}  {p.name}: {st}, {sec:.1f}s, peak commit {cm // 2**20} MB, "
              f"peak working set {ws // 2**20} MB; {how}", flush=True)
        if not ok:
            failures.append(p.name)
    shutil.rmtree(profile, ignore_errors=True)
    print(f"{len(failures)} of the crafted files exceeded the limits" if failures else "all crafted files within limits")
    return not failures


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("build")
    p.add_argument("out", type=Path)
    p = sub.add_parser("dump")
    p.add_argument("files", type=Path, nargs="+")
    p = sub.add_parser("check")
    p.add_argument("viewer", type=Path)
    p.add_argument("out", type=Path)
    p = sub.add_parser("sweep")
    p.add_argument("viewer", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--per-seed", type=int, default=120)
    p.add_argument("--seed", type=int, default=1)
    p = sub.add_parser("crafted")
    p.add_argument("out", type=Path)
    p.add_argument("--small", action="store_true")
    p = sub.add_parser("limits")
    p.add_argument("viewer", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--max-seconds", type=float, default=20)
    p.add_argument("--max-commit-mb", type=int, default=1024)
    args = parser.parse_args()
    if args.cmd == "build":
        build(args.out.resolve())
    elif args.cmd == "dump":
        for f in args.files:
            print(f, json.dumps(describe(f), indent=1, default=str))
    elif args.cmd == "check":
        raise SystemExit(0 if check(args.viewer.resolve(), args.out.resolve()) else 1)
    elif args.cmd == "sweep":
        raise SystemExit(0 if sweep(args.viewer.resolve(), args.out.resolve(), args.per_seed, args.seed) else 1)
    elif args.cmd == "crafted":
        crafted(args.out.resolve(), args.small)
    elif args.cmd == "limits":
        ok = limits(args.viewer.resolve(), args.out.resolve(), args.max_seconds, args.max_commit_mb)
        raise SystemExit(0 if ok else 1)


if __name__ == "__main__":
    main()
