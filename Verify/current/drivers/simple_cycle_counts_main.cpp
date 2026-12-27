// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstdint>
#include <numeric>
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
    constexpr int kMod = 998244353;
    const auto counts = sirkit::simple_cycle_counts_by_length(n, edges, kMod);
    verify_out << std::accumulate(counts.begin(), counts.end(), std::int64_t{0}) % kMod << '\n';
}
