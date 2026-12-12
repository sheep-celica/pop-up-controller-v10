"""Check repository Markdown files for missing local link targets."""

from __future__ import annotations

import re
import sys
from pathlib import Path
from urllib.parse import unquote


ROOT = Path(__file__).resolve().parents[1]
LINK_PATTERN = re.compile(r"\[[^]]*]\(([^)]+)\)")
SKIPPED_DIRECTORIES = {".git", ".pio"}


def markdown_files() -> list[Path]:
    return [
        path
        for path in ROOT.rglob("*.md")
        if not SKIPPED_DIRECTORIES.intersection(path.relative_to(ROOT).parts)
    ]


def missing_targets() -> list[tuple[Path, str]]:
    missing: list[tuple[Path, str]] = []
    for document in markdown_files():
        for raw_target in LINK_PATTERN.findall(document.read_text(encoding="utf-8")):
            target = raw_target.split("#", 1)[0].strip()
            if not target or target.startswith(("http://", "https://", "mailto:")):
                continue
            if not (document.parent / unquote(target)).resolve().exists():
                missing.append((document.relative_to(ROOT), raw_target))
    return missing


def main() -> int:
    missing = missing_targets()
    for document, target in missing:
        print(f"{document}: missing local target {target}")
    if missing:
        print(f"Found {len(missing)} missing local Markdown link(s).")
        return 1
    print("All local Markdown links resolve.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
