// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <vector>

int main()
{
    int n = 0, k = 0;
    std::size_t m = 0;
    verify_in >> n >> m >> k;
    std::vector<sirkit::SpanningTreePackingEdge> edges(m);
    for (auto &[u, v, weight] : edges)
    {
        verify_in >> u >> v >> weight;
    }
    if (!verify_in) return 1;
    if (const auto packing = sirkit::minimum_cost_spanning_tree_packing(n, edges, k))
    {
        verify_out << packing->cost << '\n';
    }
    else
    {
        verify_out << "Impossible\n";
    }
}
