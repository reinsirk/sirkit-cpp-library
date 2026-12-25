# SPDX-License-Identifier: CC0-1.0
"""The modular power file must also work when included before the other matrix files."""

from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "Scripts"))
import generate_gaussian_elimination as gen


class MatrixBundleTest(unittest.TestCase):
    def test_power_is_independent_of_elimination(self):
        matrix = gen.unwrap_source((ROOT / "Math/Matrix.cpp").read_text())
        power = gen.unwrap_source(gen.render(ROOT, "power").decode())
        self.assertEqual(power.count(matrix[matrix.index("#include "):].rstrip()), 1)
        self.assertLess(power.index("SIRKIT_MATRIX_ARITHMETIC_DEFINED"),
                        power.index("SIRKIT_MATRIX_POWER_MOD_DEFINED"))
        self.assertIn("MatrixPowerApplyMod(", power)
        self.assertNotIn("GaussianElimination(", power)

    def test_elimination_does_not_pull_in_power(self):
        gaussian = gen.render(ROOT)
        for data in (gaussian, gen.render_adjugate(ROOT, gaussian)):
            self.assertIn(b"GaussianElimination(", data)
            self.assertNotIn(b"SIRKIT_MATRIX_POWER_MOD_DEFINED", data)


if __name__ == "__main__":
    unittest.main()
