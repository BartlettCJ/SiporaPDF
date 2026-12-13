"""Package an existing SiporaPDF Release x64 build from a clean Windows checkout."""

import argparse
import ast
from contextlib import contextmanager
import ctypes as ct
from ctypes import wintypes as wt
import hashlib
import lzma
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile
import zlib


ROOT = Path(__file__).resolve().parents[2]
RT_RCDATA = 10
INSTALLER_PAYLOAD_ID = 1
NOTICE_ENTRY = re.compile(r'SIPORA_NOTICE\(\s*(\d+)\s*,\s*("[^"]+")\s*,\s*("[^"]+")\s*\)')
PATH_START = rb"(?<![a-z0-9\\])(?:[a-z]:[\\/](?![\\/])|\\\\(?=[a-z0-9]))"
WIDE_PATH_START = rb"(?:[a-z]\x00:\x00[\\/]\x00(?![\\/]\x00)|\\\x00\\\x00(?=[a-z0-9]\x00))"
PATH_BODY = re.compile(r"[\w.~$@() +\-/\\]{1,180}")
UNC_BODY = re.compile(r"[A-Za-z0-9][A-Za-z0-9._-]*\\[\w$.-]+(?:\\[\w.~$@() +-]+)+")
# This is DjVuLibre's fixed legacy lookup, identical on every builder.
PUBLIC_PATHS = {"c:/program files/lizardtech/profiles"}


def git(root, *args):
    return subprocess.check_output(["git", "-C", str(root), *args], encoding="utf-8", errors="replace").strip()


def clean_commit(root):
    if git(root, "status", "--porcelain", "--untracked-files=all", "--ignore-submodules=none"):
        raise ValueError("The source checkout has uncommitted or untracked files.")
    return git(root, "rev-parse", "HEAD")


def macro(path, name):
    match = re.search(rf"(?m)^#define[ \t]+{name}[ \t]+([^\n]+)$", path.read_text(encoding="utf-8"))
    if not match:
        raise ValueError(f"Missing {name} in {path.name}.")
    return match[1].strip()


def c_string(literal):
    # C hex escapes consume every following hex digit, unlike Python's two-digit \x.
    literal = re.sub(r"\\x([0-9a-fA-F]+)", lambda match: f"\\U{int(match[1], 16):08x}", literal)
    return ast.literal_eval(literal.removeprefix("L"))


def version_and_branding(root):
    header = root / "src/SiporaVersion.h"
    major = int(macro(header, "SIPORA_VERSION_MAJOR"))
    minor = int(macro(header, "SIPORA_VERSION_MINOR"))
    if not 0 <= major <= 65535 or not 0 <= minor < 1000:
        raise ValueError(f"Invalid version in {header.name}.")
    version = f"v{major}.{minor:03d}"
    config = root / "src/SiporaConfig.h"
    branding = {
        "FileVersion": version,
        "ProductVersion": version,
        "ProductName": c_string(macro(config, "kAppName")),
        "CompanyName": c_string(macro(config, "SIPORA_PUBLISHER")),
        "LegalCopyright": c_string(macro(config, "SIPORA_LEGAL_COPYRIGHT")),
    }
    return version, (major, minor, 0, 0), branding


def winapi(dll, name, result, *args):
    function = getattr(dll, name)
    function.restype = result
    function.argtypes = args
    return function


def check_version(path, numeric, expected):
    version = ct.WinDLL("version", use_last_error=True)
    get_size = winapi(version, "GetFileVersionInfoSizeW", wt.DWORD, wt.LPCWSTR, ct.c_void_p)
    get_info = winapi(version, "GetFileVersionInfoW", wt.BOOL, wt.LPCWSTR, wt.DWORD, wt.DWORD, ct.c_void_p)
    query = winapi(version, "VerQueryValueW", wt.BOOL, ct.c_void_p, wt.LPCWSTR,
                   ct.POINTER(ct.c_void_p), ct.POINTER(wt.UINT))
    size = get_size(str(path), None)
    if not size:
        raise ValueError(f"{path.name}: missing version resource.")
    data = ct.create_string_buffer(size)
    if not get_info(str(path), 0, size, data):
        raise ct.WinError(ct.get_last_error())

    def value(key):
        pointer = ct.c_void_p()
        length = wt.UINT()
        if not query(data, key, ct.byref(pointer), ct.byref(length)) or not length.value:
            raise ValueError(f"{path.name}: missing version field {key}.")
        return pointer, length.value

    fixed, length = value("\\")
    if length < 52:
        raise ValueError(f"{path.name}: incomplete fixed version information.")
    signature, _, file_ms, file_ls, product_ms, product_ls = struct.unpack("<6I", ct.string_at(fixed, 24))
    fixed_expected = ((numeric[0] << 16) | numeric[1], (numeric[2] << 16) | numeric[3])
    if signature != 0xFEEF04BD or (file_ms, file_ls) != fixed_expected or (product_ms, product_ls) != fixed_expected:
        raise ValueError(f"{path.name}: fixed file/product version does not match {expected['FileVersion']}.")

    translations, length = value(r"\VarFileInfo\Translation")
    if length % 4:
        raise ValueError(f"{path.name}: invalid version translations.")
    for language, codepage in struct.iter_unpack("<HH", ct.string_at(translations, length)):
        for key, wanted in expected.items():
            pointer, count = value(f"\\StringFileInfo\\{language:04x}{codepage:04x}\\{key}")
            actual = ct.wstring_at(pointer, count).rstrip("\0")
            if actual != wanted:
                raise ValueError(f"{path.name}: {key} is {actual!r}; expected {wanted!r}.")


@contextmanager
def resources(path):
    kernel = ct.WinDLL("kernel32", use_last_error=True)
    load_module = winapi(kernel, "LoadLibraryExW", wt.HMODULE, wt.LPCWSTR, wt.HANDLE, wt.DWORD)
    find = winapi(kernel, "FindResourceW", wt.HRSRC, wt.HMODULE, ct.c_void_p, ct.c_void_p)
    size = winapi(kernel, "SizeofResource", wt.DWORD, wt.HMODULE, wt.HRSRC)
    load = winapi(kernel, "LoadResource", wt.HGLOBAL, wt.HMODULE, wt.HRSRC)
    lock = winapi(kernel, "LockResource", ct.c_void_p, wt.HGLOBAL)
    free_module = winapi(kernel, "FreeLibrary", wt.BOOL, wt.HMODULE)
    # Map the PE as a data file. This never loads its imports or runs its entry point.
    module = load_module(str(path), None, 0x00000002)
    if not module:
        raise ct.WinError(ct.get_last_error())

    def read(resource_id):
        resource = find(module, resource_id, RT_RCDATA)
        if not resource:
            if ct.get_last_error() == 1814:  # ERROR_RESOURCE_NAME_NOT_FOUND
                return None
            raise ct.WinError(ct.get_last_error())
        count = size(module, resource)
        handle = load(module, resource)
        pointer = lock(handle) if handle else None
        if not count or not pointer:
            raise ValueError(f"{path.name}: unreadable RCDATA resource {resource_id}.")
        return ct.string_at(pointer, count)

    try:
        yield read
    finally:
        free_module(module)


def embedded_notices(root, app_name, portable, installer):
    # Match the text assembled by OpenShippedNotices in HomePage.cpp.
    table = root / "src/SiporaNotices.inc"
    notices = bytearray(f"{app_name} open-source notices\r\n".encode("utf-8"))
    entries = 0
    for line in table.read_text(encoding="utf-8-sig").splitlines():
        line = line.strip()
        if not line or line.startswith("//"):
            continue
        match = NOTICE_ENTRY.fullmatch(line)
        if not match:
            raise ValueError(f"Unrecognized notice entry in {table.name}: {line}")
        resource_id, title, filename = match.groups()
        notice = (table.parent / c_string(filename)).read_bytes()
        if portable(int(resource_id)) != notice or installer(int(resource_id)) != notice:
            raise ValueError(f"Embedded notice {resource_id} ({c_string(title)}) differs from source.")
        notices.extend(f"\r\n---- {c_string(title)} ----\r\n\r\n".encode("utf-8"))
        notices.extend(notice)
        notices.extend(b"\r\n")
        entries += 1
    if not entries:
        raise ValueError("The source notice resource table is empty.")
    print(f"Verified {entries} embedded notice resources in both executables.")
    return bytes(notices)


def installer_dll(archive, name, built_dll):
    # LzmaSimpleArchive packs a single DLL for the installer.
    if len(archive) < 37 or archive[:8] != b"LzSA\x01\0\0\0":
        raise ValueError("Expected exactly one file in the installer LzSA payload.")
    entry_size, compressed_size, size, crc = struct.unpack_from("<4I", archive, 8)
    header_end = 8 + entry_size
    if (archive[32:header_end] != name.encode("ascii") + b"\0" or header_end + 4 > len(archive)
            or zlib.crc32(archive[:header_end]) != struct.unpack_from("<I", archive, header_end)[0]):
        raise ValueError(f"Invalid installer LzSA header for {name}.")
    packed = archive[header_end + 4:]
    if not packed or len(packed) != compressed_size or size != len(built_dll):
        raise ValueError(f"Installer payload size differs from the Release x64 {name}.")
    method = packed[0]
    if method == 0xFF:
        unpacked = packed[1:]
    elif method in (0, 1) and len(packed) >= 6:
        properties, dictionary = struct.unpack_from("<BI", packed, 1)
        pb, remainder = divmod(properties, 45)
        lp, lc = divmod(remainder, 9)
        filters = [{"id": lzma.FILTER_X86}] if method == 1 else []
        filters.append({"id": lzma.FILTER_LZMA1, "dict_size": dictionary, "pb": pb, "lp": lp, "lc": lc})
        decoder = lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=filters)
        unpacked = decoder.decompress(packed[6:], max_length=size + 1)
        if not decoder.eof or decoder.unused_data:
            raise ValueError("Invalid compressed installer DLL.")
    else:
        raise ValueError("Unrecognized installer DLL compression method.")
    if zlib.crc32(unpacked) != crc or unpacked != built_dll:
        raise ValueError(f"The installer embeds a different {name} from the Release x64 build output.")


def check_binary(path, forbidden):
    data = path.read_bytes()
    pe_offset, = struct.unpack_from("<I", data, 0x3C)
    if data[:2] != b"MZ" or data[pe_offset:pe_offset + 6] != b"PE\0\0\x64\x86":
        raise ValueError(f"{path.name}: expected an x64 PE binary.")
    findings = set()
    for encoding, pattern in (("ascii", PATH_START), ("utf-16le", WIDE_PATH_START)):
        width = 1 if encoding == "ascii" else 2
        for match in re.finditer(pattern, data, re.I):
            start = match.end()
            tail = data[start:start + 360 * width].decode(encoding, errors="replace")
            suffix = PATH_BODY.match(tail)
            if not suffix:
                continue
            prefix = match[0].decode(encoding)
            body = suffix[0].strip()
            candidate = prefix + body
            normalized = candidate.replace("\\", "/").casefold()
            if prefix == "\\\\":
                if not UNC_BODY.fullmatch(body):
                    continue
            elif len(body) < 5:
                continue  # A drive and a few bytes, such as "M:\_g/", is chance data in compressed sections.
            elif "/" not in normalized[3:] and not re.fullmatch(r"[\w.$@~-]{4,}", normalized[3:]):
                continue  # Ignore short drive-like strings in machine code and compressed data.
            if normalized not in PUBLIC_PATHS:
                findings.add(candidate)
        for term in forbidden:
            token = term.encode("utf-8" if encoding == "ascii" else encoding)
            if token and re.search(re.escape(token), data, re.I):
                findings.add(repr(term))
    return [f"{path.name}: {item}" for item in sorted(findings)]


def sha256(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def package(root, build_dir, output, forbidden):
    commit = clean_commit(root)
    version, numeric, branding = version_and_branding(root)
    app_name = branding["ProductName"]
    config = root / "src/SiporaConfig.h"
    notices_name = c_string(macro(config, "SIPORA_NOTICES_FILE"))
    dll_name = c_string(macro(config, "SIPORA_INSTALL_PAYLOAD"))
    viewer_name = f"{app_name}.exe"
    settings = macro(config, "SIPORA_SETTINGS_FILE")
    if settings.startswith("kAppName "):
        settings_name = app_name + c_string(settings.split(maxsplit=1)[1])
    else:
        settings_name = c_string(settings)
    prefix = f"{app_name}-{version}"
    installer_name = f"{prefix}-64-install.exe"
    if output is None:
        common = Path(git(root, "rev-parse", "--path-format=absolute", "--git-common-dir"))
        output = common.parent.parent / "Release" / version
    if output.exists():
        raise ValueError(f"Output directory already exists: {output}")

    subprocess.run([sys.executable, root / "sipora/tools/check_notices.py"], cwd=root, check=True)
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".sipora-release-", dir=output.parent) as directory:
        scratch = Path(directory)
        products = scratch / "release"
        products.mkdir()
        portable = scratch / viewer_name
        installer = products / installer_name
        dll = scratch / dll_name
        for target in (portable, installer, dll):
            shutil.copyfile(build_dir / target.name, target)
            check_version(target, numeric, branding)

        findings = [finding for target in (portable, installer, dll) for finding in check_binary(target, forbidden)]
        if findings:
            shown = findings[:20]
            detail = "\n".join(shown)
            if len(findings) > len(shown):
                detail += f"\n... and {len(findings) - len(shown)} more."
            raise ValueError(f"Found {len(findings)} binary path or account-name matches:\n{detail}")

        with resources(portable) as viewer_resources, resources(installer) as installer_resources:
            payload = installer_resources(INSTALLER_PAYLOAD_ID)
            if not payload or viewer_resources(INSTALLER_PAYLOAD_ID) is not None:
                raise ValueError("Expected an installer payload only in the installer executable.")
            installer_dll(payload, dll_name, dll.read_bytes())
            notices = embedded_notices(root, app_name, viewer_resources, installer_resources)

        readme = (
            f"{app_name} {version} portable for Windows x64\r\n\r\n"
            f"Extract all files to a writable folder and run {viewer_name}.\r\n"
            f"Keep {settings_name} beside the executable. "
            "SiporaPDF saves its portable settings there.\r\n"
            "The portable viewer can run alongside an installed copy of SumatraPDF.\r\n\r\n"
            f"See COPYING and {notices_name} for licence terms.\r\n"
            f"The release's Corresponding Source is {prefix}-source.zip.\r\n"
        )
        portable_zip = products / f"{prefix}-64-portable.zip"
        with zipfile.ZipFile(portable_zip, "w", zipfile.ZIP_DEFLATED) as archive:
            archive.write(portable, viewer_name)
            archive.write(root / "COPYING", "COPYING")
            archive.writestr(notices_name, notices)
            archive.writestr("README.txt", readme)
            archive.writestr(settings_name, b"")
        with zipfile.ZipFile(portable_zip) as archive:
            if archive.read(notices_name) != notices:
                raise ValueError("The portable ZIP notices differ from the embedded notices.")

        source_zip = products / f"{prefix}-source.zip"
        subprocess.run(["git", "-C", str(root), "archive", "--format=zip", f"--prefix={prefix}/",
                        f"--output={source_zip}", commit], check=True)
        sums = "".join(f"{sha256(path)}  {path.name}\n" for path in (installer, portable_zip, source_zip))
        (products / "SHA256SUMS.txt").write_bytes(sums.encode("ascii"))
        if clean_commit(root) != commit:
            raise ValueError("The checkout changed while packaging. Retry from the intended commit.")
        products.rename(output)
    print(f"Packaged {version} from {commit} in {output}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--checkout", type=Path, default=ROOT, help="Clean source checkout (defaults to this script's checkout)")
    parser.add_argument("--build-dir", type=Path, help="Existing Release x64 output (defaults to CHECKOUT/out/rel64)")
    parser.add_argument("--output-dir", type=Path, help="New output directory (defaults to Release/vVERSION beside the primary checkout)")
    parser.add_argument("--forbid", action="append", default=[], metavar="TEXT",
                        help="Additional private path or account-name fragment to reject (repeatable)")
    args = parser.parse_args()
    if sys.platform != "win32":
        parser.error("Windows is required to inspect PE resources.")
    try:
        root = args.checkout.resolve()
        if Path(git(root, "rev-parse", "--show-toplevel")).resolve() != root:
            raise ValueError("--checkout must name the root of the source checkout.")
        build = args.build_dir.resolve() if args.build_dir else root / "out/rel64"
        output = args.output_dir.resolve() if args.output_dir else None
        forbidden = set(args.forbid) | {os.environ.get("USERNAME", ""), Path.home().name}
        forbidden.update(str(path) for path in (root, build))
        forbidden.update(path.as_posix() for path in (root, build))
        package(root, build, output, forbidden - {""})
    except (OSError, ValueError, SyntaxError, struct.error, lzma.LZMAError, zipfile.BadZipFile,
            subprocess.CalledProcessError) as error:
        print(error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
