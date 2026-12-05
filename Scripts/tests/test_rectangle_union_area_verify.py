# SPDX-License-Identifier: CC0-1.0
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "Verify/current/submissions/rectangle_union_area.cpp"


@unittest.skipUnless(shutil.which("g++"), "requires g++")
class RectangleUnionAreaVerifyTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        directory = Path(cls.enterClassContext(tempfile.TemporaryDirectory()))
        cls.binaries = []
        for name, flags in (("native", []), ("portable", ["-DSIRKIT_DISABLE_SIMD"])):
            binary = directory / name
            subprocess.run(["g++", "-std=c++23", "-O2", *flags, str(SOURCE), "-o", str(binary)],
                           check=True, timeout=45)
            cls.binaries.append(binary)

    def check_area(self, rectangles, expected, separator=" ", newline="\n"):
        payload = (str(len(rectangles)) + newline + newline.join(
            separator.join(map(str, rectangle)) for rectangle in rectangles) + newline).encode()
        for binary in self.binaries:
            with self.subTest(binary=binary.name):
                result = subprocess.run([str(binary)], input=payload, capture_output=True, check=True, timeout=10)
                self.assertEqual(result.stdout, f"{expected}\n".encode())

    def test_projected_time_at_shared_strip_boundaries(self):
        width = 1 << 14
        motif = [(0, 0, 2, 3 * width), (1, width - 1, 4, width + 3),
                 (2, 0, 6, 2), (3, 2 * width, 5, 2 * width + 1)]
        height = sorted({y for _, bottom, _, top in motif for y in (bottom, top)})
        area = sum(top - bottom for x in range(6) for bottom, top in zip(height, height[1:])
                   if any(l <= x < r and b <= bottom < t for l, b, r, t in motif))
        groups = 8192
        rectangles = [(32 * i + l, b, 32 * i + r, t) for i in range(groups) for l, b, r, t in motif]
        self.check_area(rectangles, area * groups)

    def test_capacity_overflow_falls_back_for_partial_and_full_strips(self):
        count = 32768
        rectangles = [(10 * i, 10000, 10 * i + 1, 10001) for i in range(count)]
        for height in (3, 1000000000):
            with self.subTest(height=height):
                repeated = (10 * count + 1, 0, 10 * count + 3, height)
                self.check_area(rectangles + [repeated] * 17, count + 2 * height)

    def test_mixed_width_tokens_cross_input_refills(self):
        rectangles = [(100000000 + 3 * i, 9 if i % 2 else 123456780,
                       100000002 + 3 * i, 10 if i % 2 else 123456781) for i in range(20000)]
        self.check_area(rectangles, 2 * len(rectangles))
        self.check_area(rectangles, 2 * len(rectangles), separator="\t ", newline="\r\n")

    def test_sorted_disjoint_x_groups_merge_overlapping_y_intervals(self):
        count = 20000
        rectangles = [(0, 4 * i, 2, 4 * i + 5) for i in range(count)]
        rectangles += [(2, 5 * i, 5, 5 * i + 2) for i in range(count)]
        self.check_area(rectangles, 2 * (4 * count + 1) + 3 * 2 * count)

    def test_containment_candidate_is_checked_against_every_rectangle(self):
        limit = 1000000000
        rectangles = [(i, i, limit - i, limit - i) for i in range(100000, 140000)]
        area = (limit - 200000) ** 2
        self.check_area(rectangles, area)
        self.check_area(rectangles[::-1], area)
        rectangles[593] = (0, 0, 2, 2)
        self.check_area(rectangles, area + 4)

    def test_sorted_x_group_rejects_late_overlap_or_decreasing_y(self):
        cases = (
            ([(0, 0, 2, 2)] * 32768 + [(1, 1, 3, 3)], 7),
            ([(0, 2, 2, 4)] * 32768 + [(0, 1, 2, 3)], 6),
        )
        for rectangles, area in cases:
            self.check_area(rectangles, area)
