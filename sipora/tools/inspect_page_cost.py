"""Summarize paint work without printing a PDF's file path or contents."""
import argparse
from collections import Counter
from decimal import Decimal
from pathlib import Path


FILTERS = frozenset("""
    /ASCIIHexDecode /ASCII85Decode /LZWDecode /FlateDecode /RunLengthDecode /CCITTFaxDecode
    /JBIG2Decode /DCTDecode /JPXDecode /Crypt
""".split())
BLEND_MODES = frozenset("""
    /Normal /Compatible /Multiply /Screen /Overlay /Darken /Lighten /ColorDodge /ColorBurn
    /HardLight /SoftLight /Difference /Exclusion /Hue /Saturation /Color /Luminosity
""".split())
FONT_TYPES = frozenset("/Type0 /Type1 /MMType1 /Type3 /TrueType /CIDFontType0 /CIDFontType2".split())


def inspect(page, pikepdf):
    ops = Counter()
    images = Counter()
    graphics = Counter()
    content_bytes = 0
    occurrences = Counter()
    shapes = Counter()
    fonts = Counter()

    def names(value, allowed):
        if isinstance(value, pikepdf.Array):
            filters = [str(item) for item in value if isinstance(item, pikepdf.Name)]
            return tuple(name if name in allowed else "other" for name in filters)
        if isinstance(value, (pikepdf.Name, str)):
            name = str(value)
            return name if name in allowed or name == "" else "other"
        return "other"

    def opacity(value):
        return str(value) if isinstance(value, (int, float, Decimal)) else "other"

    def walk(stream, resources, ancestors, copies=1):
        nonlocal content_bytes
        if isinstance(stream, pikepdf.Page):
            content = stream.obj.get("/Contents")
            if isinstance(content, pikepdf.Array):
                streams = list(content)
            else:
                streams = [content] if isinstance(content, pikepdf.Stream) else []
        else:
            streams = [stream]
        content_bytes += copies * sum(len(entry.read_bytes()) for entry in streams)
        uses = Counter()
        for inst in pikepdf.parse_content_stream(stream, "Do gs Tf f f* S s B B* b b* n W W* m l c re sh"):
            op = str(inst.operator)
            ops[op] += copies
            if op in ("Do", "gs", "Tf"):
                uses[(op, str(inst.operands[0]))] += copies
            if op in ("f", "f*", "S", "s", "B", "B*", "b", "b*", "n"):
                shapes[op] += copies
        for (op, name), count in uses.items():
            if op == "Do":
                obj = resources.get("/XObject", {}).get(name)
                if obj is None:
                    continue
                subtype = str(obj.get("/Subtype", ""))
                if subtype == "/Image":
                    size = (int(obj["/Width"]), int(obj["/Height"]), names(obj.get("/Filter", ""), FILTERS),
                            bool(obj.get("/SMask")))
                    images[size] += count
                elif subtype == "/Form":
                    occurrences[obj.objgen] += count
                    if obj.objgen not in ancestors:
                        walk(obj, obj.get("/Resources", resources), ancestors | {obj.objgen}, count)
            if op == "gs":
                gs = resources.get("/ExtGState", {}).get(name, {})
                mask = gs.get("/SMask")
                graphics[(names(gs.get("/BM", "/Normal"), BLEND_MODES),
                          opacity(gs.get("/CA", 1)), opacity(gs.get("/ca", 1)),
                          mask is not None and mask != pikepdf.Name("/None"))] += count
            if op == "Tf":
                font = resources.get("/Font", {}).get(name, {})
                fonts[names(font.get("/Subtype", ""), FONT_TYPES)] += count

    walk(page, page.resources, set())
    print("content bytes interpreted", content_bytes, "selected operators", ops.total(),
          "form invocations", occurrences.total())
    print("common operators", ops.most_common(17), "painted paths", sum(
        count for op, count in shapes.items() if op != "n"))
    print("image draws (width, height, filter, alpha mask)", images.most_common(12))
    print("graphics state (blend, stroke opacity, fill opacity, soft mask)", graphics.most_common(7))
    print("font types", dict(fonts))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pdf", type=Path, required=True, help="PDF to inspect")
    parser.add_argument("--pages", nargs="+", type=int, default=[1], help="one or more 1-based page numbers (default: 1)")
    args = parser.parse_args()
    try:
        import pikepdf
    except ImportError:
        parser.exit(1, "pikepdf is required to inspect a PDF\n")

    try:
        with pikepdf.open(args.pdf, suppress_warnings=True) as pdf:
            page_count = len(pdf.pages)
            if any(number < 1 or number > page_count for number in args.pages):
                parser.error(f"page numbers must be between 1 and {page_count}")
            print("PDF page count", page_count)
            for number in args.pages:
                print("Viewer page", number, flush=True)
                inspect(pdf.pages[number - 1], pikepdf)
    except (OSError, pikepdf.PdfError, AttributeError, KeyError, TypeError, ValueError):
        parser.exit(1, "Could not read the PDF or inspect its page resources\n")


if __name__ == "__main__":
    main()
