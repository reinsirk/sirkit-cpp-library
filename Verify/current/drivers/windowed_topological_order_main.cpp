// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <utility>
#include <vector>

int main()
{
    int n = 0, m = 0;
    verify_in >> n >> m;
    sirkit::Graph graph(n);
    for (int i = 0; i < m; ++i)
    {
        int from = 0, to = 0;
        verify_in >> from >> to;
        graph[from - 1].push_back(to - 1);
    }
    std::vector<std::pair<int, int>> windows(n);
    for (auto &[left, right] : windows)
    {
        verify_in >> left >> right;
        --left;
    }
    const auto result = sirkit::windowed_topological_order(graph, windows);
    if (!result)
    {
        verify_out << "No\n";
        return 0;
    }
    verify_out << "Yes\n";
    for (int v = 0; v < n; ++v)
    {
        verify_out << result->position[v] + 1 << (v + 1 == n ? '\n' : ' ');
    }
}
