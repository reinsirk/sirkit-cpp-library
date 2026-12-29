# SPDX-License-Identifier: CC0-1.0
"""同梱する条件付きincludeと前処理指令が残ることを確認する。"""
from pathlib import Path
import unittest

from Scripts.ci_verify import affected_paths
from Scripts.generate_shared_sources import (
    COMPOSITE_BUNDLES, FAMILY_BUNDLES, MERGED_BUNDLES, merge_includes, render,
)


class MergeIncludesTest(unittest.TestCase):
    def test_independent_simd_guards(self):
        first = [
            "#include <vector>",
            "#if defined(USE_FIRST)",
            "#include <immintrin.h>",
            "#endif",
        ]
        second = [
            "#if defined(USE_SECOND)",
            "#include <immintrin.h>",
            "#define SECOND_SIMD 1",
            "#else",
            "#define SECOND_SIMD 0",
            "#endif",
            "#include <vector>",
        ]
        self.assertEqual(merge_includes(first + second), "\n".join(first + second[:-1]))

    def test_multiple_dependencies_share_one_namespace(self):
        root = Path(__file__).resolve().parents[2]
        target = root / "Algorithm/Top_K_Cartesian_Sums.cpp"
        generated = render(root)[target]
        self.assertEqual(generated, target.read_bytes())
        source = generated.decode()
        self.assertEqual(source.count("// SIRKIT_NAMESPACE_OPEN_V1"), 1)
        self.assertEqual(source.count("#include <vector>"), 1)
        for title in ("基数選択", "基数ヒープ"):
            self.assertEqual(source.count(f"// [同梱の{title}]"), 1)
        bodies = ["RADIX_SELECT", "RADIX_HEAP", "TOP_K_CARTESIAN_SUMS"]
        pos = 0
        for name in bodies:
            guard = f"#ifndef SIRKIT_{name}_DEFINED"
            self.assertEqual(source.count(guard), 1)
            pos = source.index(guard, pos)

    def test_family_files_keep_the_standalone_guards(self):
        root = Path(__file__).resolve().parents[2]
        generated = render(root)
        for target, dependencies in FAMILY_BUNDLES.items():
            with self.subTest(target=target):
                combined = generated[root / target].decode()
                self.assertEqual(combined, (root / target).read_text())
                self.assertEqual(combined.count("// SIRKIT_NAMESPACE_OPEN_V1"), 1)
                for path, title in dependencies:
                    self.assertEqual(combined.count(f"// [同梱の{title}]"), 1)
                    for line in (root / path).read_text().splitlines():
                        if line.startswith("#ifndef SIRKIT_") and line.endswith("_DEFINED"):
                            self.assertEqual(combined.count(line), 1, line)
        # 検査を省いても、所属判定・個数・位置情報は公開される。
        lis = generated[root / "Algorithm/LIS.cpp"].decode()
        self.assertLess(lis.index("#ifndef SIRKIT_LIS_STATISTICS_DEFINED"),
                        lis.index("#ifndef SKIP_RUNTIME_CHECKS"))

    def test_only_the_basic_operations_are_transitive(self):
        root = Path(__file__).resolve().parents[2]
        generated = render(root)
        for target, base, extra in [
            ("Algorithm/Longest_Bitonic_Subsequence.cpp", "LIS_LENGTHS", "LIS_STATISTICS"),
            ("Math/Modular_Shift_Minimum.cpp", "FLOOR_SUM", "FLOOR_SUM_MOMENTS"),
            ("Math/Modular_Shift_Mex.cpp", "FLOOR_SUM", "FLOOR_SUM_MOMENTS"),
        ]:
            with self.subTest(target=target):
                code = generated[root / target].decode()
                self.assertIn(f"#define SIRKIT_{base}_DEFINED", code)
                self.assertNotIn(f"#define SIRKIT_{extra}_DEFINED", code)

    def test_lexicographic_concatenation_is_standalone(self):
        root = Path(__file__).resolve().parents[2]
        target = "String/Lexicographic_Concatenation.cpp"
        generated = render(root)[root / target]
        self.assertEqual(generated, (root / target).read_bytes())
        self.assertNotIn(b"SIRKIT_SUBSTRING_COMPARISON_DEFINED", generated)
        self.assertNotIn(target, affected_paths(["String/Substring_Comparison.cpp"])[0])
        self.assertIn(target, affected_paths(["String/Lexicographic_Concatenation/components/body.inc"])[0])

    def test_verify_follows_all_shared_sources(self):
        for target, dependencies in {**MERGED_BUNDLES, **COMPOSITE_BUNDLES}.items():
            for source, _ in dependencies:
                with self.subTest(target=target, source=source):
                    self.assertIn(target, affected_paths([source])[0])


if __name__ == "__main__":
    unittest.main()
