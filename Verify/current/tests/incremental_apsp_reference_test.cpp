// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Incremental_APSP.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <limits>
#include <random>
#include <vector>

namespace
{
using Edge = sirkit::IncrementalAPSPEdge;
void check(int n, const std::vector<Edge> &initial, const std::vector<Edge> &updates, bool undirected)
{
    constexpr std::int64_t kMissing = std::int64_t{1} << 50;
    auto arcs = initial;
    sirkit::IncrementalAPSP paths(n, initial, undirected);
    assert(paths.size() == static_cast<std::size_t>(n));
    for (std::size_t step = 0; step <= updates.size(); ++step)
    {
        if (step != 0)
        {
            const auto edge = updates[step - 1];
            arcs.push_back(edge);
            paths.add_edge(edge.from, edge.to, edge.weight);
        }
        std::vector matrix(n, std::vector<std::int64_t>(n, kMissing));
        for (int v = 0; v < n; ++v)
        {
            matrix[v][v] = 0;
        }
        for (const auto &[u, v, w] : arcs)
        {
            matrix[u][v] = std::min<std::int64_t>(matrix[u][v], w);
            if (undirected)
            {
                matrix[v][u] = std::min<std::int64_t>(matrix[v][u], w);
            }
        }
        for (int k = 0; k < n; ++k)
        {
            for (int u = 0; u < n; ++u)
            {
                for (int v = 0; v < n; ++v)
                {
                    matrix[u][v] = std::min(matrix[u][v], matrix[u][k] + matrix[k][v]);
                }
            }
        }
        for (int u = 0; u < n; ++u)
        {
            for (int v = 0; v < n; ++v)
            {
                assert(paths.distance(u, v).value_or(kMissing) == matrix[u][v]);
            }
        }
    }
}

void check_nearest_edges()
{
    constexpr auto kMax = std::numeric_limits<std::uint32_t>::max();
    for (bool undirected : {false, true})
    {
        check(6, {{0, 0, 0}, {1, 1, kMax}}, {{0, 1, 0}, {2, 0, 3}}, undirected);
        check(8, {{0, 1, kMax}, {1, 2, kMax}, {2, 3, kMax}, {3, 4, kMax}},
              {{3, 0, kMax}, {0, 4, 0}, {5, 3, kMax}}, undirected);
        // 閉路、重み0、同じ端点の辺と孤立点を含む。最軽辺の同点は入力順。
        check(9, {{1, 1, 0}, {2, 0, 2}, {2, 0, 0}, {0, 1, 0}, {1, 2, 0},
                  {4, 2, 7}, {4, 1, 7}, {5, 6, 4}, {5, 6, 9}},
              {{1, 5, 1}, {6, 3, 2}, {8, 2, 1}}, undirected);
        // 無向のときは1を通して枝同士を結ぶ。葉から追加する場合も他の行を更新する。
        check(7, {{5, 1, 1}, {2, 1, 1}, {1, 3, 1}, {3, 0, 1}, {4, 5, 1}},
              {{0, 6, 0}, {6, 2, 0}, {3, 4, 0}}, undirected);

        constexpr int n = 48;
        const int limit = n / (undirected ? 16 : 8);
        for (bool reverse : {false, true})
        {
            const auto edge = [reverse](int u, int v, std::uint32_t weight)
            {
                return reverse ? Edge{v, u, weight} : Edge{u, v, weight};
            };
            std::vector<Edge> chain;
            for (int i = 1; i < n; ++i)
            {
                chain.push_back(edge(i - 1, i, 1));
            }
            auto expanding = chain;
            auto parallel = chain;
            for (int i = 0; i < limit; ++i)
            {
                expanding.push_back(edge(n / 3, n / 2 + 2 * i, static_cast<std::uint32_t>(i + 2)));
                parallel.push_back(edge(n / 3, n * 2 / 3, static_cast<std::uint32_t>(limit + 1 - i)));
            }
            const std::vector<Edge> updates{edge(1, 20, 0), edge(47, 0, 0), edge(5, 7, 2)};
            check(n, expanding, updates, undirected);
            check(n, parallel, updates, undirected);
            for (int i = 0; i < n; ++i)
            {
                for (int j = i + 2; j < n; ++j)
                {
                    chain.push_back(edge(i, j, (i + j) % 2 == 0 ? static_cast<std::uint32_t>(j - i) : kMax));
                }
            }
            check(n, chain, updates, undirected);
            // 候補が上限の前後になるよう、最軽辺より重く、経路より軽い辺を足す。
            for (int i = 1; i <= limit + 1; ++i)
            {
                chain.push_back(edge(i, i + 18, 2));
                if (i >= limit - 1)
                {
                    check(n, chain, updates, undirected);
                }
            }
        }
    }
}

void check_forest_and_parallel_edges()
{
    constexpr int n = 48;
    std::vector<Edge> path;
    for (int u = 0; u + 1 < n; ++u)
    {
        path.push_back({u, u + 1, 1u + static_cast<std::uint32_t>(u % 2)});
    }
    const std::vector<Edge> updates{{0, 47, 1}, {46, 4, 2}, {3, 1, 0}};
    check(n, path, updates, true);
    // 森をつなぐ辺に重い多重辺を先に採用しても、安いほうを使って補正できる。
    path.insert(path.begin(), {2, 1, 90});
    for (int i = 0; i < 30; ++i)
    {
        path.push_back(i % 2 == 0 ? Edge{4, 30, 9} : Edge{30, 4, 3});
    }
    check(n, path, updates, true);
    // 異なる端点の候補を追加し、森をつないだ後に通常の計算へ切り替える。
    path.insert(path.end(), {{6, 22, 2}, {13, 31, 2}, {3, 34, 2}});
    check(n, path, updates, true);

    std::vector<Edge> cycle;
    for (int i = 0; i < n; ++i)
    {
        cycle.push_back({i, (i + 1) % n, 1});
    }
    for (int i = 20; i >= 2; --i)
    {
        cycle.push_back({0, n / 2, static_cast<std::uint32_t>(i)});
        cycle.push_back({n / 2, 0, 4});
    }
    check(n, cycle, updates, false);
}

void check_sparse_construction()
{
    constexpr int n = 48;
    // m = 3n/2 の前後。上限を超えると、同じ候補でも全体を計算し直す。
    std::vector<Edge> initial;
    for (int u = 1; u < n; ++u)
    {
        initial.push_back({u - 1, u, 2});
    }
    for (int u = 0; u < n / 2 + 2; ++u)
    {
        initial.push_back({u, u + 15, 3});
        if (u >= n / 2 - 1)
        {
            check(n, initial, {{47, 0, 0}, {14, 16, 1}}, true);
        }
    }

    // 逆向きの関数グラフ。閉路、多重辺、自己辺、孤立点を含む。
    initial = {{7, 0, 3}, {0, 1, 8}, {1, 7, 0}, {0, 1, 2}, {0, 1, 4}, {47, 47, 0}};
    for (int u = 8; u < 40; ++u)
    {
        initial.push_back({0, u, static_cast<std::uint32_t>(u)});
    }
    const std::vector<Edge> updates{{1, 47, 0}, {47, 12, 1}, {6, 0, 1}, {0, 4, 0}};
    check(n, initial, updates, false);
    // 違う始点からの入辺があれば、途中の判定結果を使わずに構築する。
    initial.push_back({1, 12, 1});
    check(n, initial, updates, false);
}

void check_candidate_columns()
{
    constexpr auto kMax = std::numeric_limits<std::uint32_t>::max();
    // 孤立点の行と列を同時に更新し、対角成分を読む前に逆向きの辺を書き込む。
    check(8, {}, {{1, 0, kMax}, {2, 1, kMax}, {0, 3, 3}, {4, 5, 0}, {6, 7, 1},
                  {1, 4, 0}, {7, 5, 0}, {7, 5, 1}}, true);
    for (int width : {7, 8, 9, 15, 16, 17, 19})
    {
        // 番号が連続、1個おき、2個おきの場合。反対側の候補や到達不能な列を挟む。
        for (int step : {1, 2, 3})
        {
            const int start = step == 1 ? width : 1;
            std::vector<Edge> edges;
            for (int i = 1; i < width; ++i)
            {
                edges.push_back({0, step * i, kMax});
                edges.push_back({start, start + step * i, 0});
            }
            const int n = start + (width - 1) * step + 1;
            check(n, edges, {{0, start, kMax}, {start, 0, 0}, {0, start, 0}, {step, n - 1, 0}}, true);
            check(n, edges, {{0, start, kMax}, {n - 1, 0, 0}, {start, step, 1}}, false);
        }
    }
}

void check_floyd_order()
{
    constexpr int n = 50;
    for (int sink : {0, n - 2})
    {
        for (bool reverse : {false, true})
        {
            std::vector<Edge> initial;
            for (int i = 0; i < n - 2; ++i)
            {
                const int u = i + (sink == 0);
                const int v = (i + 1) % (n - 2) + (sink == 0);
                initial.push_back(reverse ? Edge{v, u, 1} : Edge{u, v, 1});
                initial.push_back({u, sink, 0});
                initial.push_back({u, sink, 0});
            }
            // 終端と孤立点を含む。番号を戻した後も元の向きで辺を足せる。
            check(n, initial, {{n - 1, 2, 4}, {sink, n - 1, 0}, {1, 30, 1}}, false);
        }
    }
}
} // namespace

int main()
{
    check_nearest_edges();
    check_forest_and_parallel_edges();
    check_sparse_construction();
    check_candidate_columns();
    check_floyd_order();
    using sirkit::detail::IncrementalAPSPUnreachable;
    static_assert(IncrementalAPSPUnreachable(0) == sirkit::kInf);
    static_assert(IncrementalAPSPUnreachable(300) == sirkit::kInf);
    const volatile int large_vertex_count = std::numeric_limits<int>::max();
    assert(IncrementalAPSPUnreachable(large_vertex_count) == std::numeric_limits<std::int64_t>::max());
    check(0, {}, {}, false);
    check(1, {}, {{0, 0, 1}}, true);
    check(5, {{0, 1, 0}, {1, 2, 7}, {1, 2, 5}}, {{2, 3, 4}, {0, 3, 2}, {0, 3, 5}, {3, 4, 0}}, true);
    constexpr auto kWeight = std::numeric_limits<std::uint32_t>::max();
    check(6, {{0, 1, kWeight}, {1, 2, kWeight}}, {{2, 3, kWeight}, {3, 0, kWeight}, {0, 3, 2}, {4, 5, 0}}, false);
    std::mt19937 rng(225774);
    for (int trial = 0; trial < 720; ++trial)
    {
        const int n = 1 + rng() % 9;
        std::vector<Edge> initial, updates;
        const auto random_edge = [&]
        {
            return Edge{static_cast<int>(rng() % n), static_cast<int>(rng() % n), static_cast<std::uint32_t>(rng() % 31)};
        };
        const unsigned initially = rng() % 12;
        for (unsigned i = 0; i < initially; ++i)
        {
            initial.push_back(random_edge());
        }
        for (int i = 0; i < 20; ++i)
        {
            updates.push_back(random_edge());
        }
        check(n, initial, updates, (trial & 1) != 0);
    }

    int rejected = 0;
    try
    {
        (void)sirkit::IncrementalAPSP(-1);
    }
    catch (const std::invalid_argument &)
    {
        ++rejected;
    }
    assert(rejected == 1);
#ifndef SKIP_RUNTIME_CHECKS
    sirkit::IncrementalAPSP paths(1);
    for (const auto &edge : std::array{Edge{-1, 0, 0}, Edge{1, 0, 0}, Edge{0, -1, 0}, Edge{0, 1, 0}})
    {
        try
        {
            (void)sirkit::IncrementalAPSP(1, std::span(&edge, 1));
        }
        catch (const std::out_of_range &)
        {
            ++rejected;
        }
    }
    try
    {
        paths.add_edge(-1, 0, 1);
    }
    catch (const std::out_of_range &)
    {
        ++rejected;
    }
    try
    {
        (void)paths.distance(0, 1);
    }
    catch (const std::out_of_range &)
    {
        ++rejected;
    }
    assert(rejected == 7);
#endif
}
