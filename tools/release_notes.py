"""Stampa le note di una versione prese da CHANGELOG.md.

Uso: python tools/release_notes.py v1.2.0
"""

import re
import sys
from pathlib import Path

CHANGELOG = Path(__file__).resolve().parent.parent / "CHANGELOG.md"


def main() -> None:
    version = sys.argv[1].removeprefix("v")
    text = CHANGELOG.read_text(encoding="utf-8")
    match = re.search(
        rf"^## \[{re.escape(version)}\][^\n]*\n(.*?)(?=^## \[|\Z)", text, re.MULTILINE | re.DOTALL
    )
    if not match or not match[1].strip():
        sys.exit(f"CHANGELOG.md non descrive la versione {version}")
    sys.stdout.reconfigure(encoding="utf-8")
    print(match[1].strip())


if __name__ == "__main__":
    main()
