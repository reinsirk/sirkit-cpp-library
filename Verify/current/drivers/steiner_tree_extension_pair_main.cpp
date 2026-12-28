// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstdint>
#include <numeric>
#include <utility>
#include <vector>

int main()
{
    int n{}, k{};
    verify_in >> n >> k;
    std::vector<sirkit::SteinerTreeEdge> edges;
    for (int u = 0; u < n; ++u)
    {
        for (int v = 0; v < n; ++v)
        {
            std::int64_t weight{};
            verify_in >> weight;
            if (u < v)
            {
                edges.push_back({u, v, weight});
            }
        }
    }
    int q{};
    verify_in >> q;
    std::vector<std::pair<int, int>> pairs(q);
    for (auto &[u, v] : pairs)
    {
        verify_in >> u >> v;
        --u;
        --v;
    }
    std::vector<int> fixed(k);
    std::iota(fixed.begin(), fixed.end(), 0);
    const sirkit::SteinerTreeExtension extension(n, edges, fixed);
    for (const auto cost : extension.pair_costs(pairs))
    {
        verify_out << cost.value() << '\n';
    }
}
