"""Exercise a Windows viewer with a synthetic test PDF and Win32 messages."""

import argparse
import ctypes as c
from ctypes import wintypes as t
from pathlib import Path
import re
import shutil
import statistics
import subprocess
import tempfile
import time
import zlib


USER32 = c.WinDLL("user32", use_last_error=True)
GDI32 = c.WinDLL("gdi32", use_last_error=True)
HWND = t.HWND
LPARAM = c.c_ssize_t
WPARAM = c.c_size_t
WNDENUMPROC = c.WINFUNCTYPE(t.BOOL, HWND, LPARAM)
MONITORENUMPROC = c.WINFUNCTYPE(t.BOOL, t.HANDLE, t.HDC, c.POINTER(t.RECT), LPARAM)
USER32.GetDC.argtypes = (HWND,)
USER32.GetDC.restype = t.HDC
USER32.ReleaseDC.argtypes = (HWND, t.HDC)
USER32.EnumWindows.argtypes = (WNDENUMPROC, LPARAM)
USER32.EnumChildWindows.argtypes = (HWND, WNDENUMPROC, LPARAM)
USER32.IsWindowVisible.argtypes = (HWND,)
USER32.GetWindowThreadProcessId.argtypes = (HWND, c.POINTER(t.DWORD))
USER32.AttachThreadInput.argtypes = (t.DWORD, t.DWORD, t.BOOL)
USER32.PeekMessageW.argtypes = (c.POINTER(t.MSG), HWND, t.UINT, t.UINT, t.UINT)
USER32.GetClassNameW.argtypes = (HWND, t.LPWSTR, c.c_int)
USER32.GetClientRect.argtypes = (HWND, c.POINTER(t.RECT))
USER32.GetWindowRect.argtypes = (HWND, c.POINTER(t.RECT))
USER32.GetWindowRgn.argtypes = (HWND, t.HANDLE)
USER32.GetForegroundWindow.restype = HWND
USER32.GetParent.argtypes = (HWND,)
USER32.GetParent.restype = HWND
USER32.GetDlgItem.argtypes = (HWND, c.c_int)
USER32.GetDlgItem.restype = HWND
USER32.GetDpiForWindow.argtypes = (HWND,)
USER32.SetForegroundWindow.argtypes = (HWND,)
USER32.ShowWindow.argtypes = (HWND, c.c_int)
USER32.EnumDisplayMonitors.argtypes = (t.HDC, c.POINTER(t.RECT), MONITORENUMPROC, LPARAM)
USER32.SetWindowPos.argtypes = (HWND, HWND, c.c_int, c.c_int, c.c_int, c.c_int, t.UINT)
USER32.CreateWindowExW.argtypes = (
    t.DWORD, t.LPCWSTR, t.LPCWSTR, t.DWORD, c.c_int, c.c_int, c.c_int, c.c_int,
    HWND, t.HMENU, t.HINSTANCE, t.LPVOID,
)
USER32.CreateWindowExW.restype = HWND
USER32.DestroyWindow.argtypes = (HWND,)
USER32.PostMessageW.argtypes = (HWND, t.UINT, WPARAM, LPARAM)
USER32.SendMessageTimeoutW.argtypes = (HWND, t.UINT, WPARAM, LPARAM, t.UINT, t.UINT, c.POINTER(WPARAM))
USER32.SendMessageTimeoutW.restype = LPARAM
GDI32.GetPixel.argtypes = (t.HDC, c.c_int, c.c_int)
GDI32.GetPixel.restype = t.COLORREF
GDI32.CreateRectRgn.argtypes = (c.c_int, c.c_int, c.c_int, c.c_int)
GDI32.CreateRectRgn.restype = t.HANDLE
GDI32.DeleteObject.argtypes = (t.HANDLE,)
USER32.SetProcessDpiAwarenessContext(c.c_void_p(-4))
KERNEL32 = c.WinDLL("kernel32")
KERNEL32.GetCurrentThreadId.restype = t.DWORD

WM_CLOSE = 0x10
WM_COMMAND = 0x111
WM_GETTEXT = 0x000D
FACING, FIT_PAGE, NEXT_PAGE, PREV_PAGE, FIRST_PAGE, LAST_PAGE = 219, 274, 259, 260, 261, 262
CANVAS_CLASS = "SUMATRA_PDF_CANVAS"
REPO_ROOT = Path(__file__).resolve().parents[2]
SIPORA_SETTINGS = "SiporaPDF-settings.txt"
TRACE_NAME = "sipora-performance.csv"


def generate_proof(path, pages=72):
    if path.exists():
        return
    objects = [None, None, b"<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>"]
    side = 384
    pixels = bytes(
        ((x * 23 + y * 47) ^ (x * y + channel * 91)) & 255
        for y in range(side) for x in range(side) for channel in range(3)
    )
    image = zlib.compress(pixels)
    objects.append(
        f"<< /Type /XObject /Subtype /Image /Width {side} /Height {side} /BitsPerComponent 8 "
        f"/ColorSpace /DeviceRGB /Filter /FlateDecode /Length {len(image)} >>\nstream\n".encode()
        + image + b"\nendstream"
    )
    refs = []
    for page in range(1, pages + 1):
        refs.append(len(objects) + 1)
        content = [
            "1 1 1 rg 0 0 595 842 re f",
            "q 267 0 0 267 164 499 cm /Im Do Q",
            f"0 0 0 rg BT /F1 23 Tf 62 793 Td (Synthetic test page {page}) Tj ET",
        ]
        for i in range(2300):
            x = (i * 179 + page * 13) % 548 + 20
            y = (i * 193 + page) % 396 + 28
            content.append(f"{(i % 13) / 13:.3f} 0.55 0.35 RG {x} {y} m {x + 18} {y + 6} "
                           f"{x - 4} {y + 9} {x + 3} {y + 20} c S")
        r, g, b = proof_color(page)
        content.append(f"{r / 255:.6f} {g / 255:.6f} {b / 255:.6f} rg 120 330 355 175 re f")
        data = zlib.compress("\n".join(content).encode())
        objects.append(
            f"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] "
            f"/Resources << /Font << /F1 3 0 R >> /XObject << /Im 4 0 R >> >> "
            f"/Contents {len(objects) + 2} 0 R >>".encode()
        )
        objects.append(f"<< /Filter /FlateDecode /Length {len(data)} >>\nstream\n".encode() + data + b"\nendstream")
    objects[0] = b"<< /Type /Catalog /Pages 2 0 R >>"
    kids = " ".join(f"{ref} 0 R" for ref in refs)
    objects[1] = f"<< /Type /Pages /Count {pages} /Kids [{kids}] >>".encode()
    pdf = bytearray(b"%PDF-1.7\n%\xe2\xe3\xcf\xd3\n")
    offsets = [0]
    for number, obj in enumerate(objects, 1):
        offsets.append(len(pdf))
        pdf.extend(f"{number} 0 obj\n".encode() + obj + b"\nendobj\n")
    start = len(pdf)
    pdf.extend(f"xref\n0 {len(offsets)}\n0000000000 65535 f \n".encode())
    for offset in offsets[1:]:
        pdf.extend(f"{offset:010d} 00000 n \n".encode())
    pdf.extend(f"trailer\n<< /Size {len(offsets)} /Root 1 0 R >>\nstartxref\n{start}\n%%EOF\n".encode())
    with path.open("xb") as output:
        output.write(pdf)


def proof_color(page):
    return 35 + page * 3, 42 + page * 31 % 174, 73 + page * 37 % 152


def windows(parent=None):
    result = []

    @WNDENUMPROC
    def collect(hwnd, _):
        result.append(hwnd)
        return True

    if parent is None:
        USER32.EnumWindows(collect, 0)
    else:
        USER32.EnumChildWindows(parent, collect, 0)
    return result


def owner(hwnd):
    pid = t.DWORD()
    USER32.GetWindowThreadProcessId(hwnd, c.byref(pid))
    return pid.value


def class_name(hwnd):
    value = c.create_unicode_buffer(256)
    USER32.GetClassNameW(hwnd, value, len(value))
    return value.value


def window_text(hwnd):
    text = c.create_unicode_buffer(512)
    result = WPARAM()
    USER32.SendMessageTimeoutW(hwnd, WM_GETTEXT, len(text), c.addressof(text), 2, 1000, c.byref(result))
    return text.value


def wait_for(get_value, seconds=8):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        value = get_value()
        if value:
            return value
        time.sleep(0.025)
    return None


def command(frame, ident):
    result = WPARAM()
    if not USER32.SendMessageTimeoutW(frame, WM_COMMAND, ident, 0, 2, 4000, c.byref(result)):
        raise RuntimeError(f"Viewer timed out on command {ident}")


def missed_button(frame):
    for hwnd in windows(frame):
        if class_name(hwnd) == "Button" and USER32.IsWindowVisible(hwnd):
            text = window_text(hwnd)
            if re.search(r"\bMissed: [1-9][0-9]*", text):
                return text
    return None


def cache_control(frame):
    bar = toolbar(frame)
    for hwnd in windows(frame):
        if class_name(hwnd) == "Button" and USER32.IsWindowVisible(hwnd) and USER32.GetParent(hwnd) == bar:
            text = window_text(hwnd)
            if counts := re.search(r"(\d+)/(\d+)", text):
                return hwnd, text, int(counts[1]), int(counts[2])
    return None


def toolbar(frame):
    return next((hwnd for hwnd in windows(frame) if class_name(hwnd) == "ToolbarWindow32"), None)


def rect(hwnd, client=True):
    value = t.RECT()
    get = USER32.GetClientRect if client else USER32.GetWindowRect
    get(hwnd, c.byref(value))
    return value


def marker_present(canvas, pages):
    area = rect(canvas)
    dc = USER32.GetDC(canvas)
    if not dc:
        return False
    wanted = {proof_color(page): False for page in pages}
    try:
        for y in (area.bottom * 45 // 100, area.bottom // 2, area.bottom * 55 // 100):
            for x in range(area.right // 10, area.right * 9 // 10, max(8, area.right // 50)):
                raw = GDI32.GetPixel(dc, x, y)
                actual = (raw & 255, raw >> 8 & 255, raw >> 16 & 255)
                for rgb in wanted:
                    if all(abs(a - b) <= 2 for a, b in zip(rgb, actual)):
                        wanted[rgb] = True
            if all(wanted.values()):
                return True
        return False
    finally:
        USER32.ReleaseDC(canvas, dc)


def start_viewer(exe, profile, proof, ultra, ui_scale, add_legacy_update=False, cache=True, diagnostics=True,
                 auto_scale=False, maximize=True, idle_seconds=None):
    profile.mkdir(parents=True, exist_ok=True)
    prefs = profile / (SIPORA_SETTINGS if ultra else "SumatraPDF-settings.txt")
    settings = [
        f"CheckForUpdates = {'true' if add_legacy_update else 'false'}",
        "ReuseInstance = false", "RestoreSession = false", "ShowMenubar = true",
        "UiLanguage = en", "ShowToolbar = true", "DefaultDisplayMode = facing", "DefaultZoom = fit page",
        "ShowToc = false", "Theme = Light",
    ]
    if ultra:
        settings.append(f"UIScalePercent = {ui_scale}")
        settings.append(f"AutoUIScale = {str(auto_scale).lower()}")
        settings.append(f"PageCacheEnabled = {str(cache).lower()}")
        settings.append(f"PerformanceTraces = {str(diagnostics).lower()}")
        if idle_seconds is not None:
            settings.append(f"CacheIdleSeconds = {idle_seconds}")
    prefs.write_text("\n".join(settings) + "\n", encoding="utf-8")
    app = subprocess.Popen([str(exe), "-appdata", str(profile), str(proof)], cwd=exe.parent)
    name = "SUMATRA_PDF_ULTRA_FRAME" if ultra else "SUMATRA_PDF_FRAME"
    frame = wait_for(lambda: next((w for w in windows() if owner(w) == app.pid and class_name(w) == name), None))
    if not frame:
        state = app.poll()
        stop_viewer(app, frame)
        raise RuntimeError(f"Viewer did not create {name}. Process state: {state}")
    USER32.ShowWindow(frame, 3 if maximize else 9)
    USER32.SetForegroundWindow(frame)
    return app, frame, prefs


def stop_viewer(app, frame):
    if frame:
        USER32.PostMessageW(frame, WM_CLOSE, 0, 0)
    elif app.poll() is None:
        app.terminate()
    try:
        app.wait(timeout=15)
    except subprocess.TimeoutExpired:
        app.terminate()
        app.wait(timeout=8)


def activate_test_viewer(frame):
    if USER32.GetForegroundWindow() == frame:
        return
    previous = USER32.GetForegroundWindow()
    if not previous:
        return
    # The running test has no message queue until it makes a user32 queue call.
    message = t.MSG()
    USER32.PeekMessageW(c.byref(message), None, 0, 0, 0)
    current_thread = KERNEL32.GetCurrentThreadId()
    foreground_thread = USER32.GetWindowThreadProcessId(previous, None)
    if USER32.AttachThreadInput(current_thread, foreground_thread, True):
        try:
            USER32.SetForegroundWindow(frame)
        finally:
            USER32.AttachThreadInput(current_thread, foreground_thread, False)


def check_4k_scale(exe, root, automatic):
    monitors = []

    @MONITORENUMPROC
    def capture(_, _dc, bounds, _data):
        r = bounds.contents
        monitors.append((r.left, r.top, r.right - r.left, r.bottom - r.top))
        return True

    USER32.EnumDisplayMonitors(None, None, capture, 0)
    large = next((r for r in monitors if max(r[2:]) >= 3200 and min(r[2:]) >= 1800), None)
    if large is None:
        raise RuntimeError(f"No 4K-class monitor exposed to the viewer test: {monitors}")
    profile = root / ("warmup-4k-auto" if automatic else "warmup-4k-fixed100")
    proof = root / "synthetic-test.pdf"
    generate_proof(proof)
    app, frame, _ = start_viewer(exe, profile, proof, True, 100, auto_scale=automatic)
    try:
        if not wait_for(lambda: proof.stem in window_text(frame).lower()):
            raise RuntimeError("The synthetic test PDF did not open")
        USER32.ShowWindow(frame, 9)
        x, y, width, height = large
        USER32.SetWindowPos(frame, None, x + 30, y + 30, 1200, 850, 0x14)
        USER32.ShowWindow(frame, 3)
        if not wait_for(lambda: rect(frame).right > width - 100):
            raise RuntimeError("Viewer did not maximize on the selected display")
        tb = rect(wait_for(lambda: toolbar(frame)))
        cv = rect(next(w for w in windows(frame) if class_name(w) == CANVAS_CLASS))
        print(f"{'Automatic' if automatic else 'Fixed 100%'} on {width}x{height}, "
              f"Windows DPI {USER32.GetDpiForWindow(frame)}, toolbar {tb.bottom}px, canvas {cv.right}x{cv.bottom}")
        return tb.bottom, USER32.GetDpiForWindow(frame)
    finally:
        stop_viewer(app, frame)


def check_exposure_retention(exe, root):
    from summarize_ultra_trace import sessions

    profile = root / "retention-window"
    proof = root / "synthetic-test.pdf"
    generate_proof(proof)
    app, frame, prefs = start_viewer(exe, profile, proof, True, 100, maximize=False, idle_seconds=5)
    cover = None
    try:
        if not wait_for(lambda: proof.stem in window_text(frame).lower()):
            raise RuntimeError("The synthetic test PDF did not open")
        USER32.SetWindowPos(frame, HWND(0), 100, 100, 640, 500, 0x10)
        canvas = next(w for w in windows(frame) if class_name(w) == CANVAS_CLASS)

        def exposure_events():
            for rows in reversed(list(sessions(profile).values())):
                if any(r["event"] == "session" and r["d"] == app.pid for r in rows):
                    return [r for r in rows if r["event"] == "window_exposure"]
            return []

        def state(exposed, begin):
            newer = exposure_events()[begin:]
            return next((r for r in newer if r["b"] == exposed), None)

        if not wait_for(lambda: state(1, 0), 5):
            raise RuntimeError("The document canvas was never reported visible")
        bounds = rect(canvas, client=False)
        width, height = bounds.right - bounds.left, bounds.bottom - bounds.top
        count = len(exposure_events())
        cover = USER32.CreateWindowExW(0x08000088, "STATIC", "SiporaPDF visibility test", 0x80000000,
                                      bounds.left + width // 2, bounds.top, width // 2 + 10, height + 10,
                                      None, None, None, None)
        if not cover:
            raise c.WinError(c.get_last_error())
        USER32.SetWindowPos(cover, HWND(-1), bounds.left + width // 2, bounds.top, width // 2 + 10, height + 10, 0x50)
        time.sleep(1.25)
        if state(0, count):
            raise RuntimeError("A partly covered document window was reported hidden")
        USER32.SetWindowPos(cover, HWND(-1), bounds.left - 8, bounds.top - 8, width + 16, height + 16, 0x50)
        hidden = wait_for(lambda: state(0, count), 5)
        if not hidden:
            outside = rect(cover, client=False)
            inside = rect(canvas, client=False)
            ordering = windows()
            probe = GDI32.CreateRectRgn(0, 0, 0, 0)
            shape = USER32.GetWindowRgn(cover, probe)
            GDI32.DeleteObject(probe)
            raise RuntimeError(f"Cover was not detected. Visible {bool(USER32.IsWindowVisible(cover))}, "
                               f"above document window {cover in ordering and ordering.index(cover) < ordering.index(frame)}, "
                               f"window-region result {shape}, "
                               f"cover {(outside.left, outside.top, outside.right, outside.bottom)}, "
                               f"canvas {(inside.left, inside.top, inside.right, inside.bottom)}")
        if hidden["c"] < 300000:
            raise RuntimeError(f"Fully covered document window received only {hidden['c']} ms of grace")
        print(f"Partial cover retained visibility; full cover allowed {hidden['c']/1000:.1f}s before idle trim.")
        count = len(exposure_events())
        USER32.DestroyWindow(cover)
        cover = None
        if not wait_for(lambda: state(1, count), 5):
            raise RuntimeError("The previously covered document window was never detected on screen again")
        print("Re-exposure restored the document window's visible state.")
    finally:
        if cover:
            USER32.DestroyWindow(cover)
        stop_viewer(app, frame)
    if "CacheIdleSeconds = 5" not in prefs.read_text(encoding="utf-8-sig"):
        raise RuntimeError("A custom idle setting was overwritten by migration")

    app, frame, prefs = start_viewer(exe, root / "retention-legacy", proof, True, 100, maximize=False, idle_seconds=180)
    try:
        if not wait_for(lambda: proof.stem in window_text(frame).lower()):
            raise RuntimeError("The test PDF did not open with the legacy idle default")
    finally:
        stop_viewer(app, frame)
    if "CacheIdleSeconds = 900" not in prefs.read_text(encoding="utf-8-sig"):
        raise RuntimeError("The legacy three-minute default was not migrated")
    print("The legacy three-minute default migrated to 15 minutes; the custom setting was preserved.")


def capture_trace(exe, root, cache, diagnostics):
    profile = root / f"diagnostics-{'ultra' if cache else 'standard'}-{'on' if diagnostics else 'off'}"
    proof = root / "synthetic-test.pdf"
    generate_proof(proof)
    app, frame, _ = start_viewer(exe, profile, proof, True, 100, cache=cache, diagnostics=diagnostics)
    try:
        if not wait_for(lambda: proof.stem in window_text(frame).lower()):
            raise RuntimeError("The synthetic test PDF did not open")
        activate_test_viewer(frame)
        print(f"Page cache {'on' if cache else 'off'}, diagnostics {'on' if diagnostics else 'off'}, "
              f"foreground {USER32.GetForegroundWindow() == frame}", flush=True)
        command(frame, FACING)
        command(frame, FIT_PAGE)
        command(frame, FIRST_PAGE)
        time.sleep(1.5)
        for _ in range(2):
            for _ in range(12):
                started = time.monotonic()
                command(frame, NEXT_PAGE)
                remaining = 0.25 - (time.monotonic() - started)
                if remaining > 0:
                    time.sleep(remaining)
            command(frame, FIRST_PAGE)
            time.sleep(0.7)
    finally:
        stop_viewer(app, frame)
    trace = profile / TRACE_NAME
    if trace.exists() != diagnostics:
        raise RuntimeError("Unexpected trace state in the capture profile")
    print(profile)


def run(exe, root, ultra, ui_scale, sample):
    release = root / (f"ultra-{ui_scale}" if ultra else "baseline-render")
    proof = root / "synthetic-test.pdf"
    generate_proof(proof)
    app, frame, prefs = start_viewer(exe, release, proof, ultra, ui_scale, add_legacy_update=ultra)
    try:
        if not wait_for(lambda: proof.stem in window_text(frame).lower()):
            raise RuntimeError("The synthetic test PDF did not open")
        print("Opened the synthetic test PDF", flush=True)
        command(frame, FACING)
        command(frame, FIT_PAGE)
        command(frame, FIRST_PAGE)
        canvas = wait_for(lambda: next((w for w in windows(frame) if class_name(w) == CANVAS_CLASS), None))
        toolbar_hwnd = wait_for(lambda: toolbar(frame))
        tb = rect(toolbar_hwnd)
        cv = rect(canvas)
        print(f"DPI {USER32.GetDpiForWindow(frame)}, toolbar {tb.right}x{tb.bottom}, canvas {cv.right}x{cv.bottom}",
              flush=True)
        if sample and USER32.GetForegroundWindow() == frame:
            if wait_for(lambda: marker_present(canvas, (1, 2)), 3):
                times = []
                for _ in range(2):
                    for p in range(3, 20, 2):
                        start = time.perf_counter()
                        command(frame, NEXT_PAGE)
                        if not wait_for(lambda: marker_present(canvas, (p, p + 1)), 2):
                            break
                        times.append((time.perf_counter() - start) * 1000)
                    command(frame, FIRST_PAGE)
                    wait_for(lambda: marker_present(canvas, (1, 2)), 2)
                if times:
                    print(f"{len(times)} facing-spread GDI samples, median {statistics.median(times):.1f} ms, "
                          f"max {max(times):.1f} ms", flush=True)
            else:
                print("Could not isolate facing-spread markers on the visible desktop.", flush=True)
        if ultra and ui_scale == 100:
            command(frame, 323)  # Legacy Check for Updates ID.
            command(frame, LAST_PAGE)
            time.sleep(0.4)
            if missed_button(frame):
                raise RuntimeError("Intentional last-page seek marked intervening pages as missed")
            command(frame, FIRST_PAGE)
            for _ in range(22):
                if not USER32.PostMessageW(frame, WM_COMMAND, NEXT_PAGE, 0):
                    raise c.WinError(c.get_last_error())
            highlighted = wait_for(lambda: missed_button(frame), 3)
            if not highlighted:
                raise RuntimeError("Rapid navigation did not produce a visible missed-page counter")
            combined = cache_control(frame)
            if not combined or combined[1] != highlighted:
                raise RuntimeError("Missed pages were not reported in the toolbar cache control")
            command(frame, 231)
            if not wait_for(lambda: (missed_button(frame) or "").startswith("Missed: ")):
                raise RuntimeError("Hiding the toolbar lost the missed-page review control")
            command(frame, 231)
            if not wait_for(lambda: cache_control(frame)):
                raise RuntimeError("The review control did not return to the toolbar")
            print(f"Rapid navigation displayed a persistent counter ({highlighted}); direct seek was quiet.", flush=True)
            for _ in range(4):
                command(frame, PREV_PAGE)
            command(frame, 690)
            command(frame, 690)
    finally:
        stop_viewer(app, frame)
    if ultra and "CheckForUpdates = true" in prefs.read_text(encoding="utf-8-sig"):
        raise RuntimeError("The reopened settings still enable updates")


def check_tropical(exe, root):
    profile = root / "tropical-ui"
    proof = root / "tropical-ui-test.pdf"
    generate_proof(proof, pages=36)
    app, frame, prefs = start_viewer(exe, profile, proof, True, 100, diagnostics=False, auto_scale=True)
    about = None
    try:
        activate_test_viewer(frame)
        start = wait_for(lambda: cache_control(frame))
        if not start or start[3] != 36 or "Missed: 0" not in start[1]:
            raise RuntimeError(f"Missing combined toolbar control: {start}")

        def cached():
            control = cache_control(frame)
            if control and control[2] == control[3] and control[1].startswith("Cache ready"):
                return control
            return None

        ready = wait_for(cached, 35)
        if not ready:
            raise RuntimeError(f"Cache did not finish warming with diagnostics disabled: {cache_control(frame)}")
        print(f"Toolbar updated from {start[1]!r} to {ready[1]!r}", flush=True)
        button = ready[0]
        dpi = USER32.GetDpiForWindow(button)
        area = rect(button)
        gap = round(2 * dpi / 96)
        pad = round(5 * dpi / 96)
        track_y = area.bottom - gap - pad // 2 - 1
        teal = 17 | (191 << 8) | (200 << 16)

        def track_pixels():
            dc = USER32.GetDC(button)
            try:
                return [GDI32.GetPixel(dc, area.right * section // 4, track_y) for section in (1, 2, 3)]
            finally:
                USER32.ReleaseDC(button, dc)

        if not wait_for(lambda: track_pixels() == [teal, teal, teal]):
            raise RuntimeError(f"Completed cache did not paint across the document map: {track_pixels()}")

        def marker_endpoints():
            dc = USER32.GetDC(button)
            try:
                inset = pad + (area.right - 2 * pad) // 72
                rows = range(track_y - pad, area.bottom)
                return tuple(tuple(GDI32.GetPixel(dc, x, y) for y in rows)
                             for x in (inset, area.right - inset))
            finally:
                USER32.ReleaseDC(button, dc)

        first_marker = marker_endpoints()
        command(frame, LAST_PAGE)
        if first_marker[0] == first_marker[1] or not wait_for(lambda: marker_endpoints() == first_marker[::-1]):
            raise RuntimeError("Seeking to the last page did not move the current-view outline across the map")
        print("The current-view outline moved from the start to the end of the document map", flush=True)
        command(frame, 231)  # Toggle toolbar.
        if not wait_for(lambda: not USER32.IsWindowVisible(ready[0])):
            raise RuntimeError("Cache control stayed visible with toolbar hidden and no misses")
        command(frame, 231)
        if not wait_for(lambda: cache_control(frame)):
            raise RuntimeError("Cache control disappeared after showing the toolbar")

        USER32.PostMessageW(frame, WM_COMMAND, 319, 0)  # Settings > Options.
        settings = wait_for(lambda: next((w for w in windows() if owner(w) == app.pid and
                                          window_text(w) == "SiporaPDF Options"), None))
        if not settings:
            raise RuntimeError("Options dialog did not open")
        edits = [USER32.GetDlgItem(settings, ident) for ident in (1082, 1084)]
        if [window_text(edit) for edit in edits] != ["15", "5"] or not all(map(USER32.IsWindowVisible, edits)):
            raise RuntimeError("Recovery controls were hidden or initialized incorrectly")
        for edit, value in zip(edits, ("20", "9")):
            buffer = c.create_unicode_buffer(value)
            result = WPARAM()
            if not USER32.SendMessageTimeoutW(edit, 0x000C, 0, c.addressof(buffer), 2, 1000, c.byref(result)):
                raise RuntimeError("Changing recovery settings timed out")
        command(settings, 1)  # OK.
        for line in ("CacheIdleSeconds = 1200", "CacheBackgroundSeconds = 540"):
            if not wait_for(lambda: line in prefs.read_text(encoding="utf-8-sig")):
                raise RuntimeError(f"Options did not save {line}")
        print("Recovery settings saved as 20 minutes idle and 9 minutes background grace", flush=True)

        command(frame, 328)  # Help > About.
        about = wait_for(lambda: next((w for w in windows() if owner(w) == app.pid and
                                       class_name(w) == "SUMATRA_PDF_ABOUT" and USER32.IsWindowVisible(w)), None))
        if not about:
            raise RuntimeError("About window did not open")
        USER32.SetWindowPos(about, HWND(-1), 0, 0, 0, 0, 0x13)  # Keep the synthetic window unobscured for pixel QA.
        # Look for colored pixels in the centered icon above the title.
        def art_pixels():
            size = rect(about)
            dc = USER32.GetDC(about)
            if not dc:
                return False
            try:
                dpi = USER32.GetDpiForWindow(about)
                for y in range(18, 53, 6):
                    for x in range(-18, 19, 6):
                        pixel = GDI32.GetPixel(dc, size.right // 2 + x * dpi // 96, y * dpi // 96)
                        channels = [pixel >> shift & 255 for shift in (0, 8, 16)]
                        if pixel != 0xFFFFFFFF and max(channels) - min(channels) >= 28:
                            return True
                return False
            finally:
                USER32.ReleaseDC(about, dc)

        if not wait_for(art_pixels):
            raise RuntimeError("The About icon did not paint")
        print("The SiporaPDF icon painted in About", flush=True)
    finally:
        if about:
            USER32.PostMessageW(about, WM_CLOSE, 0, 0)
        stop_viewer(app, frame)
    if (profile / TRACE_NAME).exists():
        raise RuntimeError("Testing with diagnostics off created a trace")


def set_profile_value(settings, key, value):
    line = f"{key} = {value}"
    updated, count = re.subn(rf"(?m)^{key}[ \t]*=[^\r\n]*", lambda _: line, settings)
    return updated if count else f"{settings.rstrip()}\n{line}\n"


def check_restored_startup(exe, source_profile, page=None):
    """Measure the window message pump while a saved PDF view renders."""
    from summarize_ultra_trace import sessions

    name = SIPORA_SETTINGS
    settings = (source_profile / name).read_text(encoding="utf-8-sig")
    values = {"PerformanceTraces": "true", "RestoreSession": "true", "ReuseInstance": "false"}
    for key, value in values.items():
        settings = set_profile_value(settings, key, value)
    if page is not None:
        settings = re.sub(r"(?m)^(\s*PageNo\s*=\s*)\d+", rf"\g<1>{page}", settings)
    with tempfile.TemporaryDirectory(prefix="sipora-startup-") as folder:
        profile = Path(folder)
        (profile / name).write_text(settings, encoding="utf-8")
        trace = profile / TRACE_NAME
        app = subprocess.Popen([str(exe), "-appdata", folder], cwd=exe.parent,
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        frame = None
        began = time.monotonic()
        stall_started = None
        longest_stall = 0.0
        try:
            frame = wait_for(lambda: next((w for w in windows() if owner(w) == app.pid and
                                           class_name(w) == "SUMATRA_PDF_ULTRA_FRAME"), None))
            if not frame:
                raise RuntimeError(f"Restored viewer did not create its window: {app.poll()}")
            next_trace = began
            while time.monotonic() - began < 55:
                sample = time.monotonic()
                result = WPARAM()
                responding = USER32.SendMessageTimeoutW(frame, 0, 0, 0, 2, 200, c.byref(result))
                if not responding and stall_started is None:
                    stall_started = sample
                elif responding and stall_started is not None:
                    longest_stall = max(longest_stall, time.monotonic() - stall_started)
                    stall_started = None
                if sample >= next_trace:
                    next_trace = sample + 0.5
                    rows = next(iter(sessions(trace).values()), []) if trace.exists() else []
                    present = next((row for row in rows if row["event"] == "presented"), None)
                    if present and responding:
                        first = next((row for row in rows if row["event"] == "frame" and row["d"] and row["f"]),
                                     present)
                        print(f"First page at {first['t_us']/1e6:.2f} s. "
                              f"Restored view complete at {present['t_us']/1e6:.2f} s. "
                              f"Longest missed message probe interval was {longest_stall:.2f} s.", flush=True)
                        if longest_stall >= 1.0:
                            raise RuntimeError("The window stopped responding during the restored view render")
                        return
                time.sleep(0.075)
            raise RuntimeError("The restored PDF did not reach an exact canvas paint within 55 seconds")
        finally:
            stop_viewer(app, frame)


def check_portable_home(exe):
    with tempfile.TemporaryDirectory(prefix="sipora-home-") as folder:
        copy = Path(folder) / exe.name
        shutil.copyfile(exe, copy)
        prefs = copy.with_name(SIPORA_SETTINGS)
        prefs.write_text("ReuseInstance = false\nRestoreSession = false\n", encoding="utf-8")
        app = subprocess.Popen([str(copy)], cwd=copy.parent)
        frame = None
        try:
            frame = wait_for(lambda: next((w for w in windows() if owner(w) == app.pid and
                                           class_name(w) == "SUMATRA_PDF_ULTRA_FRAME" and
                                           USER32.IsWindowVisible(w)), None))
            if not frame:
                raise RuntimeError(f"Default launch did not open the SiporaPDF frame: {app.poll()}")
        finally:
            stop_viewer(app, frame)
        if "PageCacheEnabled = " not in prefs.read_text(encoding="utf-8-sig"):
            raise RuntimeError("Portable launch did not save settings beside the executable")
        print("Portable launch opened the SiporaPDF frame and saved settings beside the executable")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=Path, nargs="?",
                        help="viewer executable (default: the checkout's x64 release build)")
    parser.add_argument("--output-dir", "--validation-dir", type=Path,
                        help="parent for a new test directory (default: system temporary directory)")
    parser.add_argument("--baseline", action="store_true")
    parser.add_argument("--scale", type=int, default=100)
    parser.add_argument("--sample", action="store_true")
    parser.add_argument("--home", action="store_true", help="Check portable launch with settings beside a temporary copy")
    parser.add_argument("--capture", choices=("ultra", "standard", "off"), help="Run a timed trace of facing spreads")
    parser.add_argument("--4k", dest="test_4k", action="store_true", help="Compare automatic and fixed 100%% on 4K")
    parser.add_argument("--retention", action="store_true", help="Check partial and full window exposure")
    parser.add_argument("--tropical", action="store_true", help="Check the cache control, recovery options and About")
    parser.add_argument("--restore-profile", type=Path, help="Check startup against an isolated copy of a saved session")
    parser.add_argument("--startup-page", type=int, help="Override the restored page in the isolated startup test")
    args = parser.parse_args()
    if args.baseline and args.exe is None:
        parser.error("--baseline requires the path to an upstream SumatraPDF build")
    args.exe = (args.exe or REPO_ROOT / "out" / "rel64" / "SumatraPDF.exe").resolve()
    if not args.exe.is_file():
        parser.error("the viewer executable does not exist")
    if args.restore_profile:
        check_restored_startup(args.exe, args.restore_profile, args.startup_page)
        return
    if args.home:
        check_portable_home(args.exe)
        return
    if args.output_dir:
        args.output_dir.mkdir(parents=True, exist_ok=True)
    root = Path(tempfile.mkdtemp(prefix="sipora-test-", dir=args.output_dir)).resolve()
    print(f"Test output: {root}", flush=True)
    if args.tropical:
        check_tropical(args.exe, root)
        return
    if args.retention:
        check_exposure_retention(args.exe, root)
        return
    if args.test_4k:
        fixed_height, fixed_dpi = check_4k_scale(args.exe, root, False)
        auto_height, auto_dpi = check_4k_scale(args.exe, root, True)
        if fixed_dpi != auto_dpi or (auto_dpi < 216 and auto_height < fixed_height + 6):
            raise RuntimeError("Automatic scale did not enlarge the toolbar on the same 4K display")
        return
    if args.capture:
        capture_trace(args.exe, root, args.capture != "standard", args.capture != "off")
        return
    run(args.exe, root, not args.baseline, args.scale, args.sample)


if __name__ == "__main__":
    main()
