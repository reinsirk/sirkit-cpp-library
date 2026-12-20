// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Tree_Diameter_Partition.cpp"
#include <algorithm>
#include <bit>
#include <cassert>
#include <random>

using Edge = std::pair<int, int>;
using sirkit::minimum_tree_diameter_partition;

int main()
{
    std::mt19937 rng(42);
    for (int n = 0; n <= 10; ++n)
    for (int trial = 0; trial < 80; ++trial)
    {
        std::vector<Edge> edges;
        for (int v = 1; v < n; ++v)
            if (rng() % 5) edges.emplace_back(v, rng() % v);
        std::shuffle(edges.begin(), edges.end(), rng);
        const int m = static_cast<int>(edges.size());
        std::vector<int> diameter(1 << m);
        for (int mask = 0; mask < (1 << m); ++mask)
        {
            int d[10][10]{};
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) d[i][j] = i == j ? 0 : 100;
            for (int i = 0; i < m; ++i)
                if (!(mask >> i & 1))
                {
                    auto [u, v] = edges[i];
                    d[u][v] = d[v][u] = 1;
                }
            for (int k = 0; k < n; ++k)
                for (int i = 0; i < n; ++i)
                    for (int j = 0; j < n; ++j)
                        d[i][j] = std::min(d[i][j], d[i][k] + d[k][j]);
            for (auto &row : d)
                for (int x : row) if (x < 100) diameter[mask] = std::max(diameter[mask], x);
        }
        for (int r = 0; r <= n; ++r)
        {
            const auto result = minimum_tree_diameter_partition(n, edges, r);
            unsigned mask = 0;
            for (int id : result.cut_edges)
            {
                assert(0 <= id && id < m && !(mask >> id & 1));
                mask |= 1U << id;
            }
            assert(diameter[mask] <= r && result.components == n - m + std::popcount(mask));
            for (unsigned subset = 0; subset < diameter.size(); ++subset)
                assert(diameter[subset] > r || std::popcount(subset) >= std::popcount(mask));
        }
    }
    std::vector<Edge> path;
    for (int i = 1; i < 200000; ++i) path.emplace_back(i - 1, i);
    assert(minimum_tree_diameter_partition(200000, path, 3).components == 50000);
#ifndef SKIP_RUNTIME_CHECKS
    auto reject = [](int n, std::vector<Edge> e, int r = 1) {
        try { (void)minimum_tree_diameter_partition(n, e, r); }
        catch (const std::logic_error &) { return; }
        assert(false);
    };
    reject(-1, {}); reject(0, {}, -1); reject(0, {{0, 0}});
    reject(2, {{-1, 1}}); reject(2, {{2, 1}}); reject(2, {{1, -1}}); reject(2, {{1, 2}});
    reject(2, {{0, 0}}); reject(3, {{0, 1}, {1, 0}}); reject(3, {{0, 1}, {1, 2}, {2, 0}});
#endif
}
