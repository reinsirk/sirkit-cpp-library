// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <vector>

int main()
{
    int n{}, g{}, m{};
    verify_in >> n >> g >> m;
    std::vector<sirkit::GomoryHuEdge> edges;
    edges.reserve(g + m);
    // 対象者1人を除外する操作を、頂点nへの辺1本を切る操作で表す。
    for (int i = 0; i < g; ++i)
    {
        int v{};
        verify_in >> v;
        edges.push_back({v, n});
    }
    for (int i = 0; i < m; ++i)
    {
        int u{}, v{};
        verify_in >> u >> v;
        edges.push_back({u, v});
    }
    const sirkit::GomoryHuTree tree(n + 1, edges);
    verify_out << tree.min_cut(0, n)->value << '\n';
}
