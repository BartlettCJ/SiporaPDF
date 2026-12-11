"""Compare fresh viewer processes at the same locally saved PDF spread."""
import argparse
import os
import re
import subprocess
import tempfile
import time
from pathlib import Path

import verify_ultra as qa

def page_pixels(canvas):
    bounds = qa.rect(canvas)
    dc = qa.USER32.GetDC(canvas)
    if not dc:
        return (0, 0)
    try:
        counts = [0, 0]
        for y in range(16, 89, 6):
            for x in range(16, 85, 3):
                raw = qa.GDI32.GetPixel(dc, bounds.right * x // 100, bounds.bottom * y // 100)
                channels = raw & 255, raw >> 8 & 255, raw >> 16 & 255
                if max(channels) - min(channels) >= 28:
                    counts[int(x >= 50)] += 1
        return tuple(counts)
    finally:
        qa.USER32.ReleaseDC(canvas, dc)


def compare(label, exe, profile_name, frame_class, settings):
    with tempfile.TemporaryDirectory(prefix="sipora-compare-") as folder:
        (Path(folder) / profile_name).write_text(settings, encoding="utf-8")
        started = time.monotonic()
        app = subprocess.Popen([str(exe), "-appdata", folder], cwd=exe.parent,
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        frame = None
        try:
            frame = qa.wait_for(lambda: next((hwnd for hwnd in qa.windows() if qa.owner(hwnd) == app.pid and
                                             qa.class_name(hwnd) == frame_class), None))
            if not frame:
                raise RuntimeError(f"{label} did not open its own window")
            frame_at = time.monotonic() - started
            canvas = qa.wait_for(lambda: next((hwnd for hwnd in qa.windows(frame)
                                              if qa.class_name(hwnd) == qa.CANVAS_CLASS), None))
            if not canvas:
                raise RuntimeError(f"{label} has no document canvas")
            qa.USER32.SetWindowPos(frame, qa.HWND(-1), 0, 0, 0, 0, 0x13)
            qa.activate_test_viewer(frame)
            first = [None, None]
            counts = [0, 0]
            while time.monotonic() - started < 68:
                now = time.monotonic() - started
                values = page_pixels(canvas)
                for side, value in enumerate(values):
                    counts[side] = max(counts[side], value)
                    if value >= 5 and first[side] is None:
                        first[side] = now
                if all(value is not None for value in first):
                    break
                time.sleep(0.085)
            bounds = qa.rect(canvas)
            page_labels = [value for hwnd in qa.windows(frame) if qa.class_name(hwnd) == "Edit"
                           and (value := qa.window_text(hwnd)).isdigit()]
            print(label, "DPI", qa.USER32.GetDpiForWindow(frame), "canvas", (bounds.right, bounds.bottom),
                  "page fields", page_labels, "window", round(frame_at, 2),
                  "first page pixels (left, right)", [round(t, 2) if t is not None else None for t in first],
                  "pixel sample counts", counts, flush=True)
        finally:
            if frame:
                qa.USER32.PostMessageW(frame, qa.WM_CLOSE, 0, 0)
            try:
                app.wait(timeout=10)
            except subprocess.TimeoutExpired:
                app.terminate()
                app.wait(timeout=5)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--install-dir", type=Path, help="SiporaPDF install directory (default: legacy per-user install)")
    parser.add_argument("--profile", type=Path, help="source profile directory (default: INSTALL_DIR/UltraProfile)")
    parser.add_argument("--baseline-exe", type=Path, help="SumatraPDF executable (default: per-user install)")
    parser.add_argument("--page", type=int)
    parser.add_argument("--zoom")
    args = parser.parse_args()
    programs = Path(os.environ["LOCALAPPDATA"]) / "Programs"
    sipora = (args.install_dir or programs / "SumatraPDF Ultra").resolve()
    profile = args.profile or sipora / "UltraProfile"
    baseline = (args.baseline_exe or programs / "SumatraPDF" / "SumatraPDF.exe").resolve()
    sipora_exe = sipora / "SiporaPDF.exe"
    if not baseline.is_file() or not sipora_exe.is_file():
        parser.error("Both viewer executables are required")
    try:
        prefs = (profile / "SumatraPDFUltra-settings.txt").read_text(encoding="utf-8-sig")
    except (OSError, UnicodeError):
        parser.exit(1, "Could not read the source profile settings\n")
    for name in ("UltraAutoUIScale", "CheckForUpdates", "ReuseInstance"):
        prefs = qa.set_profile_value(prefs, name, "false")
    if args.page is not None:
        prefs = re.sub(r"(?m)^([ \t]*PageNo = )\d+", lambda match: match[1] + str(args.page), prefs)
    if args.zoom is not None:
        prefs = re.sub(r"(?m)^([ \t]*Zoom = ).*$", lambda match: match[1] + args.zoom, prefs)
    compare("SumatraPDF", baseline, "SumatraPDF-settings.txt", "SUMATRA_PDF_FRAME", prefs)
    compare("SiporaPDF", sipora_exe, "SumatraPDFUltra-settings.txt", "SUMATRA_PDF_ULTRA_FRAME", prefs)


if __name__ == "__main__":
    main()
