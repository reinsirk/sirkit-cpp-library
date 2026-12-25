// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Minimum_Cost_Spanning_Tree_Packing.cpp"

#include <iostream>
#include <vector>

int main()
{
    const std::vector<sirkit::SpanningTreePackingEdge> edges{
        {0, 1, 1}, {0, 2, 1}, {0, 3, 1}, {1, 2, 2}, {2, 3, 2}, {3, 1, 2}, {1, 3, 5}};
    const auto pack = sirkit::minimum_cost_spanning_tree_packing(4, edges, 2);
    if (!pack)
    {
        std::cout << "Impossible\n";
        return 0;
    }
    std::cout << pack->cost << '\n'; // 9
    for (const auto &tree : pack->trees)
    {
        for (auto id : tree) std::cout << id << ' ';
        std::cout << '\n';
    }
}
