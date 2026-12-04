#!/usr/bin/env python3
# SPDX-License-Identifier: CC0-1.0
"""Generate the Fast distributions and their Verify sources on a fresh checkout."""
from pathlib import Path
import subprocess
import sys


def generate(root: Path) -> None:
    for script, options in (
        ("generate_fast_sources.py", []),
        ("generate_variants.py", ["--fast-only"]),
        ("prepare_variant_verify.py", ["--fast-only"]),
    ):
        subprocess.run([sys.executable, "-X", "utf8", str(root / "Scripts" / script), *options],
                       cwd=root, check=True)


if __name__ == "__main__":
    generate(Path(__file__).resolve().parents[1])
