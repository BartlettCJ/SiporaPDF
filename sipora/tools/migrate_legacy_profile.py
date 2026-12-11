"""Copy the legacy UltraProfile settings once, without replacing a SiporaPDF profile."""

import argparse
import os
from pathlib import Path
import shutil
import tempfile


def migrate(legacy_dir: Path, destination_dir: Path) -> Path:
    source = legacy_dir / "SumatraPDFUltra-settings.txt"
    destination = destination_dir / "SiporaPDF-settings.txt"
    with source.open("rb") as legacy:
        destination_dir.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=destination_dir, delete=False) as staged:
            temporary = Path(staged.name)
            try:
                shutil.copyfileobj(legacy, staged)
                staged.flush()
                staged.close()
                # A hard link publishes the complete file and fails if the name already exists.
                os.link(temporary, destination)
            finally:
                staged.close()
                temporary.unlink()
    return destination


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("legacy_dir", type=Path, help="Path to the legacy UltraProfile directory")
    parser.add_argument("--destination-dir", type=Path,
                        help="Defaults to the installed profile under LOCALAPPDATA")
    args = parser.parse_args()
    destination = args.destination_dir
    if destination is None:
        local = os.environ.get("LOCALAPPDATA")
        if not local:
            parser.error("Set LOCALAPPDATA or pass --destination-dir.")
        destination = Path(local) / "SiporaPDF"
    try:
        print(migrate(args.legacy_dir, destination))
    except OSError as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
