// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <vector>

int main()
{
    int n{};
    verify_in >> n;
    std::vector<sirkit::DynamicDiameterEdge> edges;
    edges.reserve(2 * n - 1);
    for (int i = 0; i < n - 1; ++i)
    {
        int u{}, v{};
        verify_in >> u >> v;
        edges.push_back({u - 1, v - 1, 1});
    }
    // A path with at most one black leaf has length at most 2n-1.
    for (int v = 0; v < n; ++v)
    {
        edges.push_back({v, n + v, n});
    }
    sirkit::DynamicWeightedTreeDiameter tree(2 * n, edges);
    std::vector<unsigned char> black(n, 1);
    int q{};
    verify_in >> q;
    while (q-- > 0)
    {
        int v{};
        verify_in >> v;
        --v;
        black[v] ^= 1;
        tree.set_edge_weight(n - 1 + v, black[v] ? n : 0);
        verify_out << tree.diameter().length - 2 * n << '\n';
    }
}
