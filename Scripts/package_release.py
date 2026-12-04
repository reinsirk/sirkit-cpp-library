#!/usr/bin/env python3
# SPDX-License-Identifier: CC0-1.0
"""Build and validate the full release ZIP and the eight edition ZIPs."""
import argparse
from pathlib import Path

import package_compiler_libraries
import package_revised_libraries
from verify_distribution import EDITIONS, validate_archive

ROOT = Path(__file__).resolve().parents[1]


def package_release(output: Path) -> None:
    output.mkdir(parents=True, exist_ok=True)
    full = output / "sirkit-cpp-library.zip"
    package_revised_libraries.package(full)
    package_compiler_libraries.package(output, check_generators=False)
    checksums = []
    for edition in EDITIONS:
        archive = full if edition == "full" else output / f"sirkit-cpp-library_{edition}.zip"
        report = validate_archive(ROOT, archive, edition)
        if not report["ok"]:
            raise ValueError(f"{archive.name}: {report['errors']}")
        print(f"{archive.name}: verified")
        checksums.append(f"{report['archive_sha256']}  {archive.name}\n")
    (output / "SHA256SUMS").write_text("".join(checksums), encoding="utf-8", newline="\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    package_release(parser.parse_args().output)
