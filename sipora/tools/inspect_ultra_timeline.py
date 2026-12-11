"""Locate the slowest visible work and the jobs occupying its render lane."""

from collections import Counter
from pathlib import Path
import argparse
import statistics

from summarize_ultra_trace import REASONS, sessions


def secs(row, start=0):
    return (row["t_us"] - start) / 1_000_000


def ms(value):
    return f"{value / 1000:.1f} ms"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path, help="profile directory or trace CSV")
    parser.add_argument("--doc", type=int, help="filter by anonymous document ID")
    args = parser.parse_args()
    try:
        all_sessions = sessions(args.trace)
    except (OSError, UnicodeError):
        parser.exit(1, "Could not read the trace CSV\n")
    for session, raw_rows in sorted(all_sessions.items()):
        rows = sorted(raw_rows, key=lambda r: r["t_us"])
        documents = [r for r in rows if r["event"] == "document_open"]
        if not documents:
            continue
        print(f"Session {session}")
        for opened in documents:
            doc = opened["doc"]
            if args.doc is not None and doc != args.doc:
                continue
            data = [r for r in rows if r["doc"] == doc]
            start = opened["t_us"]
            view = {r["view"]: r for r in data if r["event"] == "viewport"}
            presents = {r["view"]: r for r in data if r["event"] == "presented"}
            submits = {r["request"]: r for r in data if r["event"] == "queue_submit"}
            starts = {r["request"]: r for r in data if r["event"] == "queue_start"}
            ends = {r["request"]: r for r in data if r["event"] == "render_done"}
            rasters = {r["request"]: r for r in data if r["event"] == "raster"}
            preparation = {r["request"]: r for r in data if r["event"] == "page_load"}
            drops = [r for r in data if r["event"] == "queue_drop"]
            misses = [r for r in data if r["event"] == "missed"]
            reasons = Counter(REASONS[r["a"]] for r in data if r["event"] == "prefetch_state")
            shapes = Counter((r["b"], r["c"], r["d"]) for r in view.values())
            print(f"Document {doc}, {opened['a']} pages, opened at {secs(opened):.1f}s, "
                  f"{len(presents)}/{len(view)} presented, {sum(r['a'] for r in misses)} missed additions")
            print(f"  Canvas and mode use: {shapes}")
            print(f"  Prefetch transitions: {reasons}. Queue drops: {Counter(REASONS[r['a']] for r in drops)}")
            print("  Time       views/painted  median/max paint    new misses  foreground/background renders  max queue")
            for tick in sorted({int(secs(r, start)) // 10 * 10 for r in view.values()}):
                window = [r for r in view.values() if tick <= secs(r, start) < tick + 10]
                painted = [presents[r["view"]]["a"] for r in window if r["view"] in presents]
                work = [r for r in ends.values() if tick <= secs(r, start) < tick + 10]
                waits = [r["a"] for r in starts.values() if not r["b"] and tick <= secs(r, start) < tick + 10]
                gap = sum(r["a"] for r in misses if tick <= secs(r, start) < tick + 10)
                times = f"{ms(statistics.median(painted))}/{ms(max(painted))}" if painted else "-"
                print(f"  {tick:>3}s {len(window):>6}/{len(painted):<7} {times:<23} {gap:>3} "
                      f"{sum(not r['e'] for r in work):>15}/{sum(r['e'] for r in work):<8} {ms(max(waits, default=0))}")
            print("  Longest waits of visible work that was eventually picked:")
            for r in sorted((r for r in starts.values() if not r["b"]), key=lambda r: -r["a"])[:12]:
                submit = submits.get(r["request"])
                if r["a"] < 30_000 or not submit:
                    continue
                overlap = []
                for job in ends.values():
                    beginning = starts.get(job["request"])
                    if not beginning or job["request"] == r["request"]:
                        continue
                    work_overlap = max(0, min(job["t_us"], r["t_us"]) - max(beginning["t_us"], submit["t_us"]))
                    if work_overlap > 20_000:
                        overlap.append((work_overlap, job))
                overlap.sort(key=lambda p: -p[0])
                print(f"    +{secs(r, start):6.2f}s page {r['page']:4} wait {ms(r['a'])} "
                      f"started for viewport {r['view']} ({view.get(r['view'], {}).get('page', '?')}–"
                      f"{view.get(r['view'], {}).get('a', '?')})")
                for elapsed, job in overlap[:3]:
                    load = preparation.get(job["request"], {})
                    raster = rasters.get(job["request"], {})
                    print(f"      {ms(elapsed)} overlapping page {job['page']} "
                          f"{'speculative' if job['e'] else 'foreground'} ({REASONS[job['d']]}), "
                          f"text {ms(job['b'])}, prep {ms(load.get('a', 0))}, draw {ms(raster.get('b', 0))}")
            promotions = [r for r in data if r["event"] == "queue_promote"]
            demands = [
                (starts[r["request"]]["t_us"] - r["t_us"], r) for r in promotions
                if r["request"] in starts and starts[r["request"]]["t_us"] >= r["t_us"]
            ]
            if demands:
                print("  Longest waits after an already queued prefetch was requested on screen:")
                for elapsed, r in sorted(demands, key=lambda pair: -pair[0])[:5]:
                    print(f"    +{secs(r, start):6.2f}s page {r['page']:4} after promotion {ms(elapsed)}")


if __name__ == "__main__":
    main()
