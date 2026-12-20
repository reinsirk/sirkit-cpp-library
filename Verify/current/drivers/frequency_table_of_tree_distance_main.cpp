// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

int main()
{
    int n;
    verify_in >> n;
    std::vector<std::pair<int, int>> edges;
    edges.reserve(n - 1);
    for (int i = 1; i < n; ++i)
    {
        int a, b;
        verify_in >> a >> b;
        edges.emplace_back(a, b);
    }

    const auto frequency = tree_distance_frequency(n, edges);
    for (int d = 1; d < n; ++d)
    {
        if (d > 1)
        {
            verify_out << ' ';
        }
        verify_out << frequency[d];
    }
    verify_out << '\n';
}
