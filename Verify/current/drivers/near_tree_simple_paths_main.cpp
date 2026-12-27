// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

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
    const auto counts = sirkit::near_tree_simple_path_counts(n, edges, 0, n - 1);
    for (int length = 1; length < n; ++length)
    {
        verify_out << counts[length] << (length == n - 1 ? '\n' : ' ');
    }
}
