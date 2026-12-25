# SPDX-License-Identifier: CC0-1.0
"""Check dependencies of the standalone graph files after regeneration."""

from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "Scripts"))
import generate_graph_expansion as graph


class GraphExpansionTest(unittest.TestCase):
    def test_xor_walks_includes_pair_sort_before_its_users(self):
        # Loading another pair-order library first used to hide a missing dependency.
        path = ROOT / "Graph" / "Undirected_Xor_Walks.cpp"
        source = graph.render(ROOT)[path].decode()
        spans = graph.guard_spans(source)
        first, last = spans["SIRKIT_PAIR_ORDER_SORT_DEFINED"]
        pair = (ROOT / "Algorithm" / "Pair_Xor_Order.cpp").read_text()
        a, b = graph.guard_spans(pair)["SIRKIT_PAIR_ORDER_SORT_DEFINED"]
        self.assertEqual(source[first:last], pair[a:b])
        for guard in ("SIRKIT_PAIR_XOR_ORDER_DEFINED", "SIRKIT_UNDIRECTED_XOR_WALKS_DEFINED"):
            self.assertLessEqual(last, spans[guard][0])


if __name__ == "__main__":
    unittest.main()
