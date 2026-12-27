// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <vector>

int main()
{
    int n{};
    verify_in >> n;
    std::vector<sirkit::TreePathCoverageEdge> edges(n - 1);
    for (auto &[u, v, w] : edges)
    {
        verify_in >> u >> v >> w;
        --u;
        --v;
    }
    const auto result = sirkit::maximum_tree_path_coverage(n, edges);
    for (int k = 1; k <= n; ++k)
    {
        verify_out << 2 * result.scores[k] << '\n';
    }
}
