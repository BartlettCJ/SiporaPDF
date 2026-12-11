"""Summarize SiporaPDF diagnostics without opening documents."""

import argparse
from collections import Counter, defaultdict
import csv
from pathlib import Path


REASONS = (
    "ready", "disabled", "inactive", "input/layout debounce", "idle", "power saving", "no viewport", "renderer busy",
    "memory pressure", "high zoom", "bitmap budget", "handle budget", "memory state unavailable", "invalid size",
    "queue full", "stale", "cancelled", "exact cache hit", "cache miss", "fallback", "render failed",
    "all eligible pages considered", "document closed", "idle trim", "pressure trim", "at capacity", "obsolete",
)


def trace_files(path):
    if path.is_dir():
        return [p for name in ("ultra-performance.previous.csv", "ultra-performance.csv",
                               "sipora-performance.previous.csv", "sipora-performance.csv")
                if (p := path / name).is_file()]
    return [path]


def sessions(path):
    by_session = defaultdict(list)
    for trace in trace_files(path):
        with trace.open(encoding="ascii", newline="") as source:
            for row in csv.DictReader(source):
                # An active writer may be appending the final row when we read.
                try:
                    event = row.pop("event")
                    numbers = {key: int(value) for key, value in row.items()}
                except (KeyError, TypeError, ValueError):
                    continue
                numbers["event"] = event
                by_session[numbers["session"]].append(numbers)
    return by_session


def timing(label, samples):
    if not samples:
        return
    values = sorted(samples)
    print(f"{label:<36} {len(values):>6}  {values[(len(values)-1)//2]/1000:>8.2f} ms "
          f"{values[int((len(values)-1)*0.95)]/1000:>8.2f} ms {values[-1]/1000:>8.2f} ms")


def reason_counts(rows, field="a"):
    counts = Counter(row[field] for row in rows)
    return ", ".join(f"{REASONS[key] if 0 <= key < len(REASONS) else key}={count}"
                     for key, count in counts.most_common()) or "none"


def summarize(session_id, events):
    events = sorted(events, key=lambda row: row["t_us"])
    grouped = defaultdict(list)
    for row in events:
        grouped[row["event"]].append(row)
    useful_prefetch = set()
    hits = set()
    first_lookups = {}
    for row in grouped["tile_lookup"]:
        key = (row["doc"], row["view"], row["page"], row["b"], row["c"], row["d"])
        first_lookups.setdefault(key, row["a"])
        if row["a"] == 17:
            hits.add(key)
            if row["e"]:
                useful_prefetch.add(row["request"])
    after_first_paint = {(row["doc"], row["view"]): row["t_us"] for row in grouped["presented"]}
    last_match = {}
    for row in grouped["cache_store"]:
        if row["e"] == 0:
            last_match[row["request"]] = row["t_us"]
    ready_to_paint = []
    for row in grouped["tile_lookup"]:
        presented = after_first_paint.get((row["doc"], row["view"]))
        prepared = last_match.get(row["request"])
        if presented is not None and prepared is not None and prepared <= presented and row["a"] == 17:
            ready_to_paint.append(presented - max(prepared, row["t_us"]))
    ready = sum(row["d"] == 0 for row in grouped["render_done"])
    initially_ready = sum(code == 17 for code in first_lookups.values())

    print(f"Trace session {session_id}, {len(events)} rows, {events[-1]['t_us']/1e6:.1f} sec")
    print(f"Viewports {len(grouped['viewport'])}, fully painted {len(grouped['presented'])}, "
          f"superseded before full paint {len(grouped['view_superseded'])}, "
          f"missed-page additions {sum(row['a'] for row in grouped['missed'])}")
    print(f"Successful render work {ready}/{len(grouped['render_done'])}, "
          f"prefetched tiles seen in a painted lookup {len(useful_prefetch)}, "
          f"first exact tile lookups {initially_ready}/{len(first_lookups)}, eventual hits {len(hits)}")
    dropped = sum(row["a"] for row in grouped["dropped"])
    if dropped:
        print(f"Trace rows dropped {dropped}")
    print(f"Prefetch state transitions   {reason_counts(grouped['prefetch_state'])}")
    print(f"Queue removals               {reason_counts(grouped['queue_drop'])}")
    print(f"Bitmap removals              {reason_counts(grouped['cache_drop'])}")
    print(f"Render outcomes              {reason_counts(grouped['render_done'], 'd')}")
    if grouped["cache_state"]:
        mib = 1024 * 1024
        peak = max(row["a"] for row in grouped["cache_state"])
        objects = max(row["c"] for row in grouped["cache_state"])
        print(f"Sampled peak bitmap cache    {peak/mib:.1f} MiB across up to {objects} tiles")
    if grouped["resources"]:
        peak_private = max(row["a"] for row in grouped["resources"])
        peak_working = max(row["b"] for row in grouped["resources"])
        print(f"Peak sampled process memory  {peak_private/1048576:.1f} MiB private, {peak_working/1048576:.1f} MiB working set")

    print(f"\n{'Timing':<36} {'samples':>6}  {'median':>11} {'p95':>11} {'max':>11}")
    presented = {(row["doc"], row["view"]): row["a"] for row in grouped["presented"]}
    seen_views = set()
    first_visits = []
    repeat_visits = []
    for row in grouped["viewport"]:
        key = (row["doc"], row["page"], row["a"], row["b"], row["c"], row["d"])
        paint = presented.get((row["doc"], row["view"]))
        if paint is not None and row["e"]:
            (repeat_visits if key in seen_views else first_visits).append(paint)
        seen_views.add(key)
    timing("Sequential first viewport visits", first_visits)
    timing("Sequential repeated visits", repeat_visits)
    starts = {row["request"]: row["t_us"] for row in grouped["queue_start"]}
    promotions = {}
    for row in grouped["queue_promote"]:
        started = starts.get(row["request"])
        if row["a"] == 0 and started is not None and row["t_us"] <= started:
            promotions[row["request"]] = started - row["t_us"]
    timing("Visible demand to worker dispatch", list(promotions.values()))
    for label, event, column, gate in [
        ("Viewport to exact canvas paint", "presented", "a", lambda row: True),
        ("UI layout", "relayout", "a", lambda row: True),
        ("Canvas frame paint", "frame", "a", lambda row: True),
        ("Final canvas blit", "frame", "b", lambda row: True),
        ("Tile lookup and demand enqueue", "tile_lookup", "f", lambda row: True),
        ("Foreground queue wait", "queue_start", "a", lambda row: not row["b"]),
        ("Speculative queue wait", "queue_start", "a", lambda row: row["b"]),
        ("Foreground text prepass", "render_done", "b", lambda row: not row["e"]),
        ("Foreground engine render", "render_done", "a", lambda row: not row["e"]),
        ("Speculative engine render", "render_done", "a", lambda row: row["e"]),
        ("Post-render color processing", "render_done", "c", lambda row: True),
        ("Post-render queue lock wait", "render_done", "f", lambda row: True),
        ("MuPDF page preparation", "page_load", "a", lambda row: True),
        ("MuPDF page/metadata lock wait", "page_load", "b", lambda row: True),
        ("MuPDF metadata extraction", "page_load", "c", lambda row: row["c"] > 0),
        ("MuPDF raster lock wait", "page_load", "d", lambda row: True),
        ("MuPDF surface allocation", "raster", "a", lambda row: True),
        ("MuPDF raster drawing", "raster", "b", lambda row: True),
        ("MuPDF bitmap conversion", "raster", "c", lambda row: True),
        ("Per-tile GDI blit", "tile_blit", "a", lambda row: True),
    ]:
        timing(label, [row[column] for row in grouped[event] if gate(row)])
    timing("Exact tile lookup to canvas paint", [sample for sample in ready_to_paint if sample >= 0])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path", type=Path, help="profile directory or trace CSV")
    parser.add_argument("--all", action="store_true", help="include each saved run")
    args = parser.parse_args()
    try:
        by_session = sessions(args.path)
    except (OSError, UnicodeError):
        parser.exit(1, "Could not read the trace CSV\n")
    if not by_session:
        raise SystemExit("No diagnostics rows found")
    selected = sorted(by_session) if args.all else [max(by_session)]
    for session_id in selected:
        summarize(session_id, by_session[session_id])


if __name__ == "__main__":
    main()
