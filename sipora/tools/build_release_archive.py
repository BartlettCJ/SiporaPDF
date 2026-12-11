"""Package a built local release and its reproducible source diff."""

from pathlib import Path
import argparse
import hashlib
import os
import subprocess
import tempfile
import zipfile


SOURCE = Path(__file__).resolve().parents[2]
UPSTREAM = "16c59fde8b824ab54c56f23aef910a6fdd874ad0"


def git(*args):
    return subprocess.run(["git", *args], cwd=SOURCE, stdout=subprocess.PIPE, check=True).stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path, help="release-safe Markdown to include as README.md")
    parser.add_argument("--workspace", type=Path, help="private workspace (default: SIPORA_WORKSPACE or checkout parent)")
    parser.add_argument("--release-dir", type=Path, help="archive destination (default: WORKSPACE/Release)")
    editions = parser.add_mutually_exclusive_group()
    editions.add_argument("--diagnostics", action="store_true")
    editions.add_argument("--warmup", action="store_true")
    editions.add_argument("--sipora", action="store_true")
    args = parser.parse_args()
    git("-c", "core.whitespace=cr-at-eol", "diff", "--check", UPSTREAM)
    patch = git("diff", "--binary", UPSTREAM, "--")
    untracked_header = git("ls-files", "--", "src/UltraPresentation.h")
    if not untracked_header:
        raise SystemExit("Include src/UltraPresentation.h in the index with git add -N before packaging.")
    with tempfile.TemporaryDirectory(prefix="sumatra-ultra-patch-") as test_dir:
        env = dict(os.environ, GIT_INDEX_FILE=str(Path(test_dir) / "index"))
        subprocess.run(["git", "read-tree", UPSTREAM], cwd=SOURCE, env=env, check=True)
        subprocess.run(["git", "apply", "--cached", "--check", "-"], input=patch, cwd=SOURCE, env=env, check=True)

    workspace = args.workspace or Path(os.environ.get("SIPORA_WORKSPACE") or SOURCE.parent)
    destination = args.release_dir or workspace / "Release"
    destination.mkdir(parents=True, exist_ok=True)
    edition = "warmup-4k" if args.warmup else "diagnostics" if args.diagnostics else "preview"
    archive_name = "SiporaPDF-x64.zip" if args.sipora else f"SumatraPDF-Ultra-{edition}-x64.zip"
    archive = destination / archive_name
    executable_name = "SiporaPDF.exe" if args.sipora else "SumatraPDFUltra.exe"
    patch_name = "SiporaPDF.patch" if args.sipora else "SumatraPDF-Ultra.patch"
    binary = SOURCE / "out" / "rel64" / "SumatraPDF.exe"
    with binary.open("rb") as binary_file:
        sha = hashlib.file_digest(binary_file, "sha256").hexdigest()
    validation_script = Path(__file__).with_name("verify_ultra.py")
    with tempfile.NamedTemporaryFile(dir=destination, suffix=".zip", delete=False) as stage:
        staged_path = Path(stage.name)
    with zipfile.ZipFile(staged_path, "w", zipfile.ZIP_DEFLATED, compresslevel=4) as bundle:
        bundle.write(binary, executable_name)
        bundle.write(args.report, "README.md")
        bundle.write(validation_script, "validation/verify_ultra.py")
        if args.diagnostics or args.warmup or args.sipora:
            bundle.write(validation_script.with_name("summarize_ultra_trace.py"), "validation/summarize_ultra_trace.py")
        if args.warmup or args.sipora:
            bundle.write(validation_script.with_name("inspect_ultra_timeline.py"), "validation/inspect_ultra_timeline.py")
        for name in ("AUTHORS", "COPYING", "COPYING.BSD"):
            bundle.write(SOURCE / name, f"licenses/{name}")
        bundle.writestr(f"source/{patch_name}", patch)
        bundle.writestr("SHA256.txt", f"{sha}  {executable_name}\n")
    with zipfile.ZipFile(staged_path) as bundle:
        bad_member = bundle.testzip()
        if bad_member:
            raise RuntimeError(f"Zip integrity check failed: {bad_member}")
    os.replace(staged_path, archive)
    print(archive)
    print(sha)


if __name__ == "__main__":
    main()
