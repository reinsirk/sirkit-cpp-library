// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>
#include <vector>

int main()
{
    int n{}, q{};
    std::int64_t limit{};
    verify_in >> n >> q >> limit;
    std::vector<sirkit::DynamicDiameterEdge> edges(n - 1);
    for (auto &[u, v, weight] : edges)
    {
        verify_in >> u >> v >> weight;
        --u;
        --v;
    }
    sirkit::DynamicWeightedTreeDiameter tree(n, edges);
    std::int64_t last = 0;
    while (q-- > 0)
    {
        int d{};
        std::int64_t e{};
        verify_in >> d >> e;
        const int id = static_cast<int>((d + last) % (n - 1));
        tree.set_edge_weight(id, (e + last) % limit);
        last = tree.diameter().length;
        verify_out << last << '\n';
    }
}
