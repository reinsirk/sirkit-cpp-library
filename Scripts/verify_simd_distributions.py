#!/usr/bin/env python3
# SPDX-License-Identifier: CC0-1.0
"""ライブラリページと同じCPU別ソースを生成し、独立参照テストを実行する。"""

import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

from generate_variants import ARCHITECTURE_LABELS, ROOT, architecture_source


LIBRARIES = (
    "Algorithm/Small_Sort.cpp",
    "DataStructure/Dynamic_Bitset.cpp",
    "Math/Binary_Matrix.cpp",
    "Math/Set_Power_Series.cpp",
)
FIXTURES = (
    "small_sort_reference_test.cpp",
    "dynamic_bitset_reference_test.cpp",
    "binary_matrix_reference_test.cpp",
    "coverage_binary_matrix_bitset_shared_test.cpp",
    "set_power_series_reference_test.cpp",
)


def verify(build: Path, architecture: str, compiler: list[str], qemu: str | None) -> None:
    for library in LIBRARIES:
        source = (ROOT / "Variants/Portable" / library).read_text(encoding="utf-8")
        destination = build / library
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_text(architecture_source(source, architecture), encoding="utf-8")

    relative_tests = Path("Verify/current/tests")
    test_directory = build / relative_tests
    test_directory.mkdir(parents=True)
    for fixture in FIXTURES:
        shutil.copyfile(ROOT / relative_tests / fixture, test_directory / fixture)

    flags = ["-std=c++23", "-O2", "-UNDEBUG"]
    if architecture == "arm64":
        flags.append("-DSIRKIT_TEST_REQUIRE_NEON")
    runner = [qemu] if qemu else []
    if qemu:
        flags.append("-static")
    for fixture in FIXTURES:
        test = relative_tests / fixture
        binary = test.stem
        subprocess.run(compiler + flags + [str(test), "-o", binary], cwd=build, check=True, timeout=120)
        subprocess.run(runner + [f"./{binary}"], cwd=build, check=True, timeout=120)
        print(f"{architecture} {test.stem}: PASS", flush=True)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--architecture", choices=ARCHITECTURE_LABELS, required=True)
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--compiler-arg", action="append", default=[])
    parser.add_argument("--qemu")
    args = parser.parse_args()
    compiler = shutil.which(args.compiler)
    if compiler is None:
        parser.error(f"コンパイラが見つかりません: {args.compiler}")
    emulator = shutil.which(args.qemu) if args.qemu else None
    if args.qemu and emulator is None:
        parser.error(f"QEMUが見つかりません: {args.qemu}")

    with tempfile.TemporaryDirectory(prefix="sirkit_simd_") as directory:
        verify(Path(directory), args.architecture, [str(Path(compiler).absolute()), *args.compiler_arg],
               str(Path(emulator).absolute()) if emulator else None)


if __name__ == "__main__":
    main()
