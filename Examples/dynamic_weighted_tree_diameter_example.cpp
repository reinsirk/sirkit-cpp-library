// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Dynamic_Weighted_Tree_Diameter.cpp"

#include <cassert>

int main()
{
    sirkit::DynamicWeightedTreeDiameter tree(4, {{0, 1, 4}, {1, 2, 2}, {1, 3, 1}});
    assert(tree.size() == 4);
    assert(tree.diameter().length == 6); // 0 → 1 → 2
    tree.set_edge_weight(2, 7);
    assert(tree.edge_weight(2) == 7);
    const auto [length, from, to] = tree.diameter();
    assert(length == 11);
    assert((from == 0 && to == 3) || (from == 3 && to == 0));
}
