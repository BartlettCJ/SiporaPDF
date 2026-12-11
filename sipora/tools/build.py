"""Advance the SiporaPDF release counter and build both Windows x64 binaries."""

import argparse
import ctypes
from ctypes import wintypes
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile


SOURCE = Path(__file__).resolve().parents[2]


def find_msbuild() -> str:
    vswhere = Path(os.environ.get("ProgramFiles(x86)", "")) / "Microsoft Visual Studio/Installer/vswhere.exe"
    if vswhere.is_file():
        result = subprocess.run(
            [vswhere, "-latest", "-products", "*", "-requires", "Microsoft.Component.MSBuild",
             "-find", r"MSBuild\Current\Bin\amd64\MSBuild.exe"],
            check=True, capture_output=True, encoding="utf-8", errors="replace",
        )
        for line in result.stdout.splitlines():
            if Path(line.strip()).is_file():
                return line.strip()
    exe = shutil.which("MSBuild.exe")
    if exe:
        return exe
    raise FileNotFoundError("MSBuild was not found. Pass --msbuild or set SIPORA_MSBUILD.")


def bump_version(header: Path) -> str:
    data = header.read_bytes()
    major = re.search(rb"(?m)^#define SIPORA_VERSION_MAJOR (\d+)\r?$", data)
    minor = re.search(rb"(?m)^#define SIPORA_VERSION_MINOR (\d+)\r?$", data)
    if not major or not minor or int(minor[1]) >= 1000:
        raise ValueError("Invalid SiporaPDF version header.")

    new_major, new_minor = divmod(int(major[1]) * 1000 + int(minor[1]) + 1, 1000)
    updated = (data[:major.start(1)] + str(new_major).encode("ascii")
               + data[major.end(1):minor.start(1)] + str(new_minor).encode("ascii")
               + data[minor.end(1):])
    with tempfile.NamedTemporaryFile(dir=header.parent, delete=False) as staged:
        temporary = Path(staged.name)
        try:
            staged.write(updated)
            staged.close()
            if header.read_bytes() != data:
                raise RuntimeError("The version changed during this build request. Retry after the other edit completes.")
            os.replace(temporary, header)
        finally:
            staged.close()
            temporary.unlink(missing_ok=True)
    return f"v{new_major}.{new_minor:03d}"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--msbuild", default=os.environ.get("SIPORA_MSBUILD"), help="Path to MSBuild.exe")
    parser.add_argument("--gentle-priority", type=Path,
                        default=Path.home() / ".local/bin/gentle_priority.py",
                        help="Path to the local gentle_priority.py helper")
    args = parser.parse_args()
    try:
        msbuild = args.msbuild or find_msbuild()
        if not Path(msbuild).is_file() and not shutil.which(msbuild):
            raise FileNotFoundError(msbuild)
        if not args.gentle_priority.is_file():
            raise FileNotFoundError(args.gentle_priority)

        windows = ctypes.WinDLL("kernel32", use_last_error=True)
        windows.CreateMutexW.argtypes = [wintypes.LPVOID, wintypes.BOOL, wintypes.LPCWSTR]
        windows.CreateMutexW.restype = wintypes.HANDLE
        windows.CloseHandle.argtypes = [wintypes.HANDLE]
        windows.ReleaseMutex.argtypes = [wintypes.HANDLE]
        mutex = windows.CreateMutexW(None, True, r"Global\SiporaPDF-Release-Build")
        if not mutex:
            raise ctypes.WinError(ctypes.get_last_error())
        if ctypes.get_last_error() == 183:  # ERROR_ALREADY_EXISTS
            windows.CloseHandle(mutex)
            raise RuntimeError("A SiporaPDF release build is already active.")
        try:
            version = bump_version(SOURCE / "src/SiporaVersion.h")
            print(f"SiporaPDF {version}", flush=True)
            result = subprocess.run(
                [sys.executable, args.gentle_priority, "--run", msbuild, "vs2022/SumatraPDF.sln",
                 "/t:SumatraPDF;SumatraPDF-dll", "/p:Configuration=Release", "/p:Platform=x64",
                 "/m:3", "/nr:false", "/v:minimal"],
                cwd=SOURCE,
            )
            print(f"SiporaPDF {version} {'built' if result.returncode == 0 else 'build failed'}")
            return result.returncode
        finally:
            windows.ReleaseMutex(mutex)
            windows.CloseHandle(mutex)
    except (OSError, RuntimeError, ValueError, subprocess.CalledProcessError) as error:
        print(error, file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
