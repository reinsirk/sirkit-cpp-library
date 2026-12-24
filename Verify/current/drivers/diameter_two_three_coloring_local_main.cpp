// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <utility>
#include <vector>

int main()
{
    int n = 0, listed = 0;
    std::size_t m = 0;
    verify_in >> n >> m >> listed;
    std::vector<int> allowed(listed ? n : 0);
    for (int &mask : allowed)
    {
        verify_in >> mask;
    }
    std::vector<std::pair<int, int>> edges(m);
    for (auto &[u, v] : edges)
    {
        verify_in >> u >> v;
    }
    if (!verify_in) return 1;
    const auto colors = sirkit::three_coloring_diameter_two(n, edges, allowed);
    if (!colors)
    {
        verify_out << "No\n";
        return 0;
    }
    if (colors->size() != static_cast<std::size_t>(n)) return 1;
    for (int v = 0; v < n; ++v)
    {
        const int c = (*colors)[v];
        if (c < 0 || c > 2 || (listed && !(allowed[v] & (1 << c)))) return 1;
    }
    for (const auto &[u, v] : edges)
    {
        if ((*colors)[u] == (*colors)[v]) return 1;
    }
    verify_out << "Yes\n";
}
