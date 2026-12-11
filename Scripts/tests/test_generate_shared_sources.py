# SPDX-License-Identifier: CC0-1.0
"""同梱する条件付きincludeと前処理指令が残ることを確認する。"""
import unittest

from Scripts.generate_shared_sources import merge_includes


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


if __name__ == "__main__":
    unittest.main()
