"""Check licence coverage against the checked-in Release x64 project graph."""

from pathlib import Path
import os
import re
import sys
import xml.etree.ElementTree as ET


ROOT = Path(__file__).resolve().parents[2]
INDEX = ROOT / "sipora" / "THIRD-PARTY-NOTICES.md"
EMBEDDED = ROOT / "src" / "SiporaNotices.inc"
NAMESPACE = {"ms": "http://schemas.microsoft.com/developer/msbuild/2003"}
TARGETS = ("SumatraPDF", "SumatraPDF-dll", "PdfFilter", "PdfPreview", "PdfFilter2", "PdfPreview2")
BUILD_ITEMS = {"ClCompile", "ClInclude", "CustomBuild", "MASM", "ResourceCompile", "Library", "Object"}


def release_x64(element):
    condition = element.get("Condition")
    if not condition:
        return True
    condition = condition.replace("$(Configuration)", "Release").replace("$(Platform)", "x64")
    match = re.fullmatch(r"'([^'$]*)'\s*(==|!=)\s*'([^'$]*)'", condition.strip())
    if not match:
        raise ValueError(f"Unsupported project condition: {condition}")
    left, operator, right = match.groups()
    equal = left.casefold() == right.casefold()
    return equal if operator == "==" else not equal


def project_path(project, value):
    value = value.strip().strip('"').replace("\\", "/")
    directory = project.parent.as_posix()
    value = value.replace("$(ProjectDir)", directory + "/").replace("$(SolutionDir)", directory + "/")
    return Path(os.path.abspath(project.parent / value))


def linked_ext(project, visited, components):
    if project in visited:
        return
    visited.add(project)
    tree = ET.parse(project)

    def record(path):
        if path.is_relative_to(ROOT / "ext"):
            name = path.relative_to(ROOT / "ext").parts[0]
            components.setdefault(f"ext/{name}".casefold(), set()).add(project.relative_to(ROOT).as_posix())

    for group in tree.findall("ms:ItemGroup", NAMESPACE):
        if not release_x64(group):
            continue
        for item in group:
            kind = item.tag.rsplit("}", 1)[-1]
            include = item.get("Include")
            if kind not in BUILD_ITEMS and kind != "ProjectReference":
                continue
            if not include or not release_x64(item):
                continue
            if any(release_x64(flag) and flag.text.lower() == "true"
                   for flag in item.findall("ms:ExcludedFromBuild", NAMESPACE)):
                continue
            if kind == "ProjectReference":
                linked_ext(project_path(project, include), visited, components)
            else:
                for value in include.split(";"):
                    record(project_path(project, value))

    for group in tree.findall("ms:ItemDefinitionGroup", NAMESPACE):
        if not release_x64(group):
            continue
        for tool in ("Link", "Lib"):
            directories = [
                project_path(project, value)
                for item in group.findall(f"ms:{tool}/ms:AdditionalLibraryDirectories", NAMESPACE)
                if release_x64(item)
                for value in (item.text or "").split(";")
            ]
            for deps in group.findall(f"ms:{tool}/ms:AdditionalDependencies", NAMESPACE):
                if release_x64(deps):
                    for dep in (deps.text or "").split(";"):
                        value = dep.strip().strip('"')
                        record(project_path(project, value))
                        if re.fullmatch(r"[^/\\]+\.lib", value, flags=re.I):
                            for directory in directories:
                                if directory.is_relative_to(ROOT / "ext") and (directory / value).is_file():
                                    record(directory / value)


def read_index():
    index = INDEX.read_text(encoding="utf-8")
    paths = {INDEX.parent / path for path in re.findall(r"\]\((licenses/[^)]+)\)", index)}
    for path in sorted(paths):
        if not path.is_file() or not path.stat().st_size:
            raise ValueError(f"Missing licence text: {path.relative_to(ROOT).as_posix()}")
    entries = set()
    for line in index.splitlines():
        row = re.match(r"^\| `([^`]+)` \| (.+) \|$", line)
        if not row:
            continue
        component, columns = row.groups()
        if component.casefold() in entries:
            raise ValueError(f"Duplicate notice entry: {component}")
        if not re.search(r"\]\(licenses/[^)]+\)", columns):
            raise ValueError(f"Missing licence link for {component}")
        entries.add(component.casefold())
    return entries, paths


def check_embedded(entries, paths, source):
    errors = []
    ids = set()
    embedded_texts = set()
    expected_texts = {path.read_bytes() for path in paths}
    for line in source.splitlines():
        if not line.strip().startswith("SIPORA_NOTICE"):
            continue
        match = re.fullmatch(r'\s*SIPORA_NOTICE\(\s*(\d+)\s*,\s*"[^"]+"\s*,\s*"([^"]+)"\s*\)\s*', line)
        if not match:
            raise ValueError(f"Unrecognized SIPORA_NOTICE entry: {line}")
        resource_id, value = match.groups()
        if resource_id in ids:
            errors.append(f"Duplicate SIPORA_NOTICE resource ID: {resource_id}")
        ids.add(resource_id)
        path = project_path(EMBEDDED, value.replace("\\\\", "\\"))
        if not path.is_file() or not path.stat().st_size:
            errors.append(f"Missing embedded notice text: {value}")
            continue
        relative = path.relative_to(ROOT).parts
        component = ()
        if relative[0] in {"ext", "packages"}:
            component = relative[:2]
        elif relative[:3] == ("mupdf", "resources", "fonts"):
            component = relative[:4]
        content = path.read_bytes()
        if (component and "/".join(component).casefold() not in entries) or content not in expected_texts:
            errors.append(f"Embedded notice is absent from the package index: {value}")
        else:
            embedded_texts.add(content)
    for path in sorted(paths):
        if path.read_bytes() not in embedded_texts:
            errors.append(f"Missing embedded notice: {path.relative_to(ROOT).as_posix()}")
    return errors


def main():
    try:
        entries, paths = read_index()
        components = {}
        visited = set()
        for projects in ("vs2022", "vs2026"):
            for target in TARGETS:
                linked_ext(ROOT / projects / f"{target}.vcxproj", visited, components)
        errors = [
            f"No licence entry for {name} ({', '.join(sorted(components[name]))})"
            for name in sorted(components.keys() - entries)
        ]
        if EMBEDDED.is_file():
            errors.extend(check_embedded(entries, paths, EMBEDDED.read_text(encoding="utf-8-sig")))
    except (OSError, ValueError, ET.ParseError) as error:
        errors = [str(error)]
    if errors:
        print("\n".join(errors), file=sys.stderr)
        return 1
    print(f"Notices cover {len(components)} ext components across {len(visited)} Release x64 projects.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
