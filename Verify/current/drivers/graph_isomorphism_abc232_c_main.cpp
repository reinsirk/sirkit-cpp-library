// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <utility>
#include <vector>

int main()
{
    int n = 0, m = 0;
    verify_in >> n >> m;
    auto read = [m]
    {
        std::vector<std::pair<int, int>> edges(m);
        for (auto &[u, v] : edges)
        {
            verify_in >> u >> v;
            --u;
            --v;
        }
        return edges;
    };
    const auto first = read();
    const auto second = read();
    verify_out << (sirkit::graphs_isomorphic(n, first, second) ? "Yes\n" : "No\n");
}
