"""Build the SiporaPDF manual from docs/md (requires markdown-it-py 4.2.0)."""

import argparse
import csv
from html import escape
from html.parser import HTMLParser
import lzma
import os
from pathlib import Path
import posixpath
import re
import struct
import sys
import tempfile
from urllib.parse import unquote, urlsplit, urlunsplit
from zlib import crc32

from markdown_it import MarkdownIt


ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "docs/md"
ARCHIVE = ROOT / "docs/manual.dat"
INDEX = "index.html"
ASSETS = ("manual.css", "favicon.ico", "favicon.svg", "command-search.js")


def render_commands(tokens, index, options, env):
    rows = [row for row in csv.reader(tokens[index].content.splitlines(), strict=True) if row]
    if not rows or len(rows[0]) not in (3, 4):
        raise ValueError("command tables must have a three- or four-column header")
    header = "".join(f'<th scope="col">{escape(cell)}</th>' for cell in rows[0])
    body = []
    for row in rows[1:]:
        if not 3 <= len(row) <= len(rows[0]):
            raise ValueError(f"invalid command row: {row!r}")
        command, keys, label, *notes = row
        note_cell = f"<td>{escape(next(iter(notes), ''))}</td>" if len(rows[0]) == 4 else ""
        body.append(f"<tr><td><code>{escape(command)}</code></td><td>{escape(keys)}</td>"
                    f"<td>{escape(label)}</td>{note_cell}</tr>")
    return ('<div class="table-scroll"><table class="commands">'
            f'<thead><tr>{header}</tr></thead><tbody>{chr(10).join(body)}</tbody></table></div>\n')


def render_page(markdown, source, names):
    text = source.read_text(encoding="utf-8")
    if source.name == "Keyboard-shortcuts.md":
        text = re.sub(r"^:columns\s*$", "", text, flags=re.MULTILINE)
    tokens = markdown.parse(text)
    title = None
    title_end = 0
    sections = []
    ids = set()
    searchable = False
    for index, token in enumerate(tokens):
        if token.type == "heading_open":
            heading = "".join(part.content for part in tokens[index + 1].children)
            # Preserve the upstream slugs and suffix duplicates in document order.
            base = re.sub(r"[^a-z0-9_ -]", "", heading.lower()).replace(" ", "-") or "section"
            anchor = base
            suffix = 2
            while anchor in ids:
                anchor = f"{base}-{suffix}"
                suffix += 1
            token.attrSet("id", anchor)
            ids.add(anchor)
            if token.tag == "h1" and title is None:
                title = heading
                title_end = index + 3
            if token.tag == "h2":
                sections.append(f'<li><a href="#{anchor}">{escape(heading)}</a></li>')
        elif token.type == "inline":
            if token.content == ":search:":
                searchable = True
                tokens[index - 1].hidden = tokens[index + 1].hidden = True
                token.children = markdown.parseInline(
                    '<div id="command-search" hidden><label for="command-filter">Filter commands</label> '
                    '<input type="search" id="command-filter" placeholder="Name, keys or description">'
                    '<p id="command-search-status" role="status"></p></div>'
                )[0].children
            for child in token.children:
                if child.type != "link_open":
                    continue
                url = urlsplit(child.attrGet("href"))
                if not url.scheme and not url.netloc and url.path.lower().endswith(".md"):
                    original = unquote(url.path).removeprefix("./")
                    if original not in names:
                        raise ValueError(f"{source.name}: unknown Markdown page {original!r}")
                    child.attrSet("href", urlunsplit(url._replace(path=names[original])))
        elif token.type == "fence" and token.info.strip() == "commands":
            token.type = "commands"

    if not title:
        raise ValueError(f"{source.name}: expected a level-one heading")
    toc = f'<nav class="toc" aria-label="On this page"><ul>{"".join(sections)}</ul></nav>' if sections else ""
    body = (markdown.renderer.render(tokens[:title_end], markdown.options, {}) + toc + "\n"
            + markdown.renderer.render(tokens[title_end:], markdown.options, {}))
    home = '<nav aria-label="Manual"><a href="index.html">SiporaPDF Manual</a></nav>'
    script = '<script src="command-search.js" defer></script>' if searchable else ""
    return f"""<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'self' file:; img-src 'self' file:; script-src 'self' file:; base-uri 'none'; form-action 'none'">
<title>{escape(title)}{' | SiporaPDF Manual' if names[source.name] != INDEX else ''}</title>
<link rel="stylesheet" href="manual.css">
<link rel="icon" href="favicon.ico" sizes="any">
<link rel="icon" href="favicon.svg" type="image/svg+xml">
{script}
<header>{home if names[source.name] != INDEX else ''}</header>
<main>
{body}</main>
</html>
""".encode("utf-8")


class PageLinks(HTMLParser):
    def __init__(self, content):
        super().__init__()
        self.anchors = set()
        self.duplicates = set()
        self.links = []
        self.feed(content.decode("utf-8"))
        self.close()

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        for anchor in {attrs.get("id"), attrs.get("name") if tag == "a" else None} - {None}:
            if anchor in self.anchors:
                self.duplicates.add(anchor)
            self.anchors.add(anchor)
        for attr in ("href", "src", "poster", "data" if tag == "object" else "srcset"):
            if attr in attrs:
                self.links.append((tag, attr, attrs[attr]))


def external_kind(url):
    host = url.hostname
    if url.scheme not in ("http", "https") or not host or "." not in host or re.search(r"\s", host):
        return "invalid external destination"
    if (host == "sumatrapdfreader.org" or host.endswith(".sumatrapdfreader.org")
            or (host == "github.com" and url.path.lower().startswith("/sumatrapdfreader/"))
            or (host == "www.apptranslator.org" and url.path == "/app/SumatraPDF")):
        return "upstream"
    return "third party"


def check_links(files, pages):
    problems = []
    external = {}
    indexed = set()
    images = set()
    count = 0
    for name, page in pages.items():
        problems.extend(f"{name}: duplicate anchor #{anchor}" for anchor in sorted(page.duplicates))
        for tag, attr, href in page.links:
            url = urlsplit(href)
            if url.scheme or url.netloc:
                kind = external_kind(url)
                external.setdefault((href, kind), set()).add(name)
                if kind.startswith("invalid") or (tag, attr) != ("a", "href"):
                    problems.append(f"{name}: invalid external link or remote asset {href!r}")
                continue
            path = unquote(url.path)
            target = posixpath.normpath(posixpath.join(posixpath.dirname(name), path)) if path else name
            fragment = unquote(url.fragment)
            if tag == "img" and attr == "src" and target.startswith("img/"):
                images.add(target)
            if (target not in files or path.startswith("/") or "\\" in path or attr == "srcset"
                    or (fragment and (target not in pages or fragment not in pages[target].anchors))):
                problems.append(f"{name}: broken {tag} {attr}={href!r}")
            if name == INDEX and (tag, attr) == ("a", "href"):
                indexed.add(target)
            count += 1
    problems.extend(f"{name}: missing from {INDEX}" for name in sorted(pages.keys() - indexed - {INDEX}))
    for (href, kind), refs in sorted(external.items()):
        print(f"{kind}\t{href}\t{', '.join(sorted(refs))}")
    print(f"{len(pages)} pages, {count} local references, {len(images)} images, "
          f"{len(external)} external links (classified offline)")
    if problems:
        raise ValueError("\n".join(problems))
    return images


def build_site():
    sources = sorted(SOURCE.glob("*.md"))
    names = {path.name: path.with_suffix(".html").name for path in sources}
    if INDEX not in names.values() or len(set(name.casefold() for name in names.values())) != len(names):
        raise ValueError("Expected index.md and unique page names")
    markdown = MarkdownIt("commonmark", {"typographer": True}).enable(["table", "replacements", "smartquotes"])
    markdown.renderer.rules["commands"] = render_commands
    files = {names[path.name]: render_page(markdown, path, names) for path in sources}
    pages = {name: PageLinks(data) for name, data in files.items()}
    files.update({name: (SOURCE / "assets" / name).read_bytes() for name in ASSETS})
    files.update({name: (ROOT / name).read_bytes() for name in ("AUTHORS", "COPYING")})
    images = {path.relative_to(SOURCE).as_posix(): path for path in (SOURCE / "img").rglob("*") if path.is_file()}
    # Check names before reading image data and ship only images referenced by the manual.
    referenced = check_links(files.keys() | images.keys(), pages)
    files.update({name: images[name].read_bytes() for name in sorted(referenced)})
    return files


def make_archive(files):
    # LZSA as read by src/utils/LzmaSimpleArchive.cpp. Zero FILETIMEs keep the
    # bytes independent of filesystem metadata. LZMA-alone's size field is omitted.
    if len(files) > 128:
        raise ValueError("The viewer's LZSA reader supports at most 128 files")
    header = bytearray(struct.pack("<4sI", b"LzSA", len(files)))
    payload = bytearray()
    for name, data in sorted(files.items()):
        encoded = name.replace("/", "\\").encode("utf-8") + b"\0"
        alone = lzma.compress(data, format=lzma.FORMAT_ALONE, preset=6)
        packed = b"\0" + alone[:5] + alone[13:]
        if len(packed) > len(data):
            packed = b"\xff" + data
        header.extend(struct.pack("<IIIIQ", 24 + len(encoded), len(packed), len(data), crc32(data), 0))
        header.extend(encoded)
        payload.extend(packed)
    return bytes(header) + struct.pack("<I", crc32(header)) + payload


def write_if_changed(path, data):
    if path.is_file() and path.read_bytes() == data:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
        staged = Path(stream.name)
        try:
            stream.write(data)
            stream.close()
            os.replace(staged, path)
        finally:
            staged.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "out/manual-site", help="static site folder")
    parser.add_argument("--check", action="store_true", help="validate links and check docs/manual.dat without writing")
    args = parser.parse_args()
    try:
        files = build_site()
        archive = make_archive(files)
        if args.check:
            if not ARCHIVE.is_file() or ARCHIVE.read_bytes() != archive:
                raise ValueError("docs/manual.dat is stale. Run python sipora/tools/build_manual.py and commit it.")
        else:
            existing = {path.relative_to(args.output).as_posix() for path in args.output.rglob("*") if not path.is_dir()}
            if existing - files.keys():
                raise ValueError(f"Site output contains unrelated or stale files: {args.output}. Choose an empty folder.")
            for name, data in sorted(files.items()):
                write_if_changed(args.output / name, data)
            write_if_changed(ARCHIVE, archive)
        print(f"docs/manual.dat: {len(files)} entries, {len(archive):,} bytes")
    except (ValueError, OSError, csv.Error, lzma.LZMAError) as error:
        print(error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
