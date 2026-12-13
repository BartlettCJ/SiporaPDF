# SiporaPDF maintainer tools

Run these examples from the checkout root with Python 3.11 or later. Paths in the examples are caller-supplied inputs and outputs.

| Tool | Invocation and purpose |
| --- | --- |
| `build.py` | `python sipora/tools/build.py` advances the release counter and builds both Release x64 viewer variants under `out/rel64`. Use `--msbuild` to select the toolchain or `--gentle-priority` to supply a local process launcher. |
| `build_manual.py` | `python sipora/tools/build_manual.py --check` validates the manual's links and compares the generated archive with `docs/manual.dat`. Omit `--check` to rebuild the archive and static site. Requires `markdown-it-py`. |
| `check_notices.py` | `python sipora/tools/check_notices.py` checks the notices and licence files against the Release x64 project inputs. |
| `verify_ultra.py` | `python sipora/tools/verify_ultra.py --scale 90 --output-dir out/viewer-tests` exercises the checkout's `out/rel64/SiporaPDF.exe` with a generated PDF. Each run prints its fresh output directory. Omit `--output-dir` to use the system temporary directory. |
| `summarize_ultra_trace.py` | `python sipora/tools/summarize_ultra_trace.py path/to/sipora-performance.csv --all` summarizes render, prefetch and paint activity. It also accepts a trace directory and reads the previous rotated file and legacy trace names. |
| `inspect_ultra_timeline.py` | `python sipora/tools/inspect_ultra_timeline.py path/to/sipora-performance.csv --doc 1` shows viewport paint times, visible waits and overlapping jobs. It accepts the same trace inputs as the summarizer. |
| `kf8_test.py` | `python sipora/tools/kf8_test.py build path/to/fixtures` writes synthetic Kindle test books (reflowable and fixed-layout KF8, joint and KF8-only, DRM-flagged copies) with Amazon's kindlegen from Kindle Previewer 3, plus synthetic `.kpf` packages. `check out/rel64/SiporaPDF.exe path/to/fixtures` opens each in the viewer and compares page counts; `sweep` opens corrupted copies and reports crashes, hangs and memory peaks; `dump` prints a book's KF8 structure. |
| `inspect_page_cost.py` | `python sipora/tools/inspect_page_cost.py --pdf path/to/synthetic-test.pdf --pages 1 2` reports operator and rendering-resource counts for selected one-based pages. Requires `pikepdf`. |

The viewer verifier requires an interactive Windows desktop and may bring test windows to the foreground. Use `--help` for its modes. Pass an upstream SumatraPDF executable explicitly with `--baseline`. Pass `--restore-profile` with a test profile directory containing `SiporaPDF-settings.txt` to measure startup from an isolated copy of the settings. Documents referenced by that test session must be available locally.
