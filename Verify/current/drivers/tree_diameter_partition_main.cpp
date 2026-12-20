// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <utility>
#include <vector>

int main()
{
    int n{}, k{};
    verify_in >> n >> k;
    std::vector<std::pair<int, int>> edges(n - 1);
    for (auto &[u, v] : edges)
    {
        verify_in >> u >> v;
        --u;
        --v;
    }
    int lo = -1, hi = n / 2;
    while (hi - lo > 1)
    {
        const int mid = (lo + hi) / 2;
        if (sirkit::minimum_tree_diameter_partition(n, edges, 2 * mid).components <= k)
            hi = mid;
        else
            lo = mid;
    }
    verify_out << hi << '\n';
}
