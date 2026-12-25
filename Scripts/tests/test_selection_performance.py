# SPDX-License-Identifier: CC0-1.0
"""Validate the full selection workloads independently of the generator formulas."""
from bisect import bisect_right
from fractions import Fraction
from pathlib import Path
import tempfile
import unittest

from Verify.ci import performance_cases


def _full_cases(identifier):
    with tempfile.TemporaryDirectory() as directory:
        for plan in performance_cases.case_plans(identifier):
            result = performance_cases.generate_case(plan, Path(directory) / plan["name"])
            rows = Path(result["input_path"]).read_text().splitlines()
            answer = Path(result["expected_path"]).read_text().strip()
            yield plan["scenario"], plan["dimensions"]["n"], rows, answer


class SelectionPerformanceTests(unittest.TestCase):
    def test_full_medians_cover_a_signed_gap_and_a_tie(self):
        for identifier in ("radix_select", "small_sort"):
            for scenario, n, rows, answer in _full_cases(identifier):
                with self.subTest(identifier=identifier, scenario=scenario):
                    size, row = rows
                    values = sorted(map(int, row.split()))
                    self.assertEqual(int(size), n)
                    self.assertEqual(len(values), n)
                    self.assertTrue(1 <= n <= 1000)
                    self.assertTrue(-1000 <= values[0] <= values[-1] <= 1000)
                    lower, upper = values[(n - 1) // 2], values[n // 2]
                    self.assertEqual(2 * Fraction(answer), lower + upper)
                    if scenario == "even_signed_gap":
                        self.assertEqual(len(set(values)), n)
                        self.assertLess(lower, 0)
                        self.assertGreater(upper, 0)
                        self.assertEqual((lower + upper) % 2, 1)
                    else:
                        self.assertEqual(n % 2, 1)
                        self.assertGreater(values.count(lower), 1)

    def test_full_product_rank_without_expanding_the_matrix(self):
        for scenario, n, rows, answer in _full_cases("sorted_matrix_selection"):
            with self.subTest(scenario=scenario):
                size, k = map(int, rows[0].split())
                left, right = (list(map(int, row.split())) for row in rows[1:])
                self.assertEqual((size, len(left), len(right)), (n, n, n))
                self.assertTrue(1 <= n <= 30000 and 1 <= k <= n * n)
                self.assertTrue(all(1 <= x <= 10**9 for x in left + right))

                # Check the two edges of the rank block using exact division.
                # Materializing the full Cartesian product would take 900 million entries.
                value = int(answer)
                right.sort()
                below = sum(bisect_right(right, (value - 1) // x) for x in left)
                through = sum(bisect_right(right, value // x) for x in left)
                self.assertLess(below, k)
                self.assertLessEqual(k, through)
                self.assertGreater(value, 2**31 - 1)
                if scenario == "scrambled_product_diagonal":
                    self.assertEqual((len(set(left)), len(set(right))), (n, n))
                    self.assertEqual(k, n * n // 2 + 1)
                else:
                    self.assertEqual(k, below + 1)
                    self.assertGreaterEqual(through - below, n * n // 2)
