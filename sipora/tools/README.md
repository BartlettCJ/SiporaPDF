# SiporaPDF developer tools

Run the examples from the checkout root. The Python tools use Python 3.11 or later. Build and icon paths resolve from the checkout containing these scripts. Verification and archive output default to `Validation` and `Release` beside the checkout, respectively. Set `SIPORA_WORKSPACE` or pass `--workspace` to choose a different parent. In a linked worktree, point that setting at your private workspace if the checkout lives under a dedicated worktree directory.

## `verify_ultra.py`

Exercises a Windows viewer build with a generated PDF and an explicit app-data directory. The executable defaults to the checkout's `out/rel64/SumatraPDF.exe`. Pass `--validation-dir` to set the test directory directly. The example uses a separate directory and a fixed scale that skips the extended navigation checks.

```powershell
python sipora/tools/verify_ultra.py --scale 90 --validation-dir ../Validation/quick-check
```

The regular checks write a synthetic PDF, settings and any generated trace CSVs to the test directory. Use `--baseline` for an upstream executable and `--sample` for optional facing-page paint timing. The `--capture`, `--4k`, `--retention` and `--tropical` modes cover trace capture, toolbar scaling, window exposure, and cache and settings UI. The `--home` mode checks portable settings using a temporary copy of the executable. The `--restore-profile` mode opens a saved session from a temporary settings copy and reports paint and responsiveness timings. It reads the supplied profile's PDF references locally. Viewer checks require an interactive Windows desktop.

## `summarize_ultra_trace.py`

Reports render, prefetch, cache and paint statistics to stdout without opening the documents. Supply a trace CSV or the directory containing `sipora-performance.csv` and its optional rotated copy. It also reads older trace files named `ultra-performance.csv`. It reads the latest session by default. Pass `--all` to include older sessions.

```powershell
python sipora/tools/summarize_ultra_trace.py ../Validation/trace-profile --all
```

## `inspect_ultra_timeline.py`

Reads the same CSV files and prints viewport paint times, visible render waits and overlapping jobs. Use `--doc` to select an anonymous numeric document ID from the trace. This tool uses the trace reader in the adjacent summarizer.

```powershell
python sipora/tools/inspect_ultra_timeline.py ../Validation/trace-profile
```

## `compare_startup_local.py`

Compares first paint for a saved spread in SumatraPDF and SiporaPDF on a Windows desktop. It reads `UltraProfile/SumatraPDFUltra-settings.txt` from the SiporaPDF installation and launches both viewers with temporary copies of the settings. Stdout contains timings, canvas dimensions and pixel counts. The original settings are read-only.

```powershell
python sipora/tools/compare_startup_local.py --page 1 --zoom "fit page"
```

The SiporaPDF installation defaults to `%LOCALAPPDATA%\Programs\SumatraPDF Ultra`. Pass `--install-dir`, `--profile` or `--baseline-exe` to override the corresponding inputs. The baseline defaults to `%LOCALAPPDATA%\Programs\SumatraPDF\SumatraPDF.exe`.

## `inspect_page_cost.py`

Reads PDF streams with `pikepdf` and prints counts of selected operators, paint operations, image draws and other rendering resources. It accepts a PDF directly or finds the last available PDF in the settings file's history. Page numbers are one-based and default to page 1. The tool reads only and emits aggregate statistics.

```powershell
python sipora/tools/inspect_page_cost.py --pdf ../Validation/sample.pdf --pages 1 2
```

Pass `--profile` to select a settings directory, or `--install-dir` to read `UltraProfile` under a different installation directory. By default it looks under `%LOCALAPPDATA%\Programs\SumatraPDF Ultra`.

## `install_ultra.ps1`

Installs the checkout's x64 release executable and `gfx/SiporaPDF.ico` for local development. It verifies the SHA-256 of the copy, keeps a backup when replacing an existing executable, and updates the per-user Start menu shortcut. It requires Windows PowerShell and a built executable. Use `-WhatIf` to check the inputs without writing anything.

```powershell
.\sipora\tools\install_ultra.ps1 -WhatIf
```

The destination defaults to `%LOCALAPPDATA%\Programs\SumatraPDF Ultra`. Pass `-InstallDirectory` to use another directory, or `-SourceBinary` to select a different local executable.

## `build_release_archive.py`

Retains the legacy local archive builder. It reads the checkout's x64 release executable, licenses, validation scripts, source diff against the pinned upstream commit, and a release-safe Markdown file supplied by the caller. It checks the patch against a temporary Git index and writes a verified ZIP containing the selected files and the binary's SHA-256. It requires Git and the upstream base commit. Pass `--release-dir` to set the archive destination directly.

```powershell
python sipora/tools/build_release_archive.py path/to/release-notes.md --sipora
```
