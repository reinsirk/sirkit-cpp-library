// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    int n{}, m{};
    verify_in >> n >> m;
    std::vector<std::pair<int, int>> edges(m);
    for (auto &[u, v] : edges)
    {
        verify_in >> u >> v;
        --u;
        --v;
    }

    constexpr std::uint32_t kMod = 998244353;
    const sirkit::ConnectedSpanningSubgraphs<kMod> subgraphs(n, edges);
    const auto count = subgraphs.component_distribution(0);
    for (int v = 1; v < n; ++v)
    {
        std::uint64_t answer = 0;
        for (int mask = 0; mask < (1 << n); ++mask)
        {
            if (mask & (1 << v))
            {
                answer += count[mask];
            }
        }
        verify_out << answer % kMod << '\n';
    }
}
