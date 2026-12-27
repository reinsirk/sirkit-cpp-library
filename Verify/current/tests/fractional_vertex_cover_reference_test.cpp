// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_FRACTIONAL_VERTEX_COVER_DEFINED
#include "../../../Graph/Fractional_Vertex_Cover.cpp"
#endif
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Edges = std::vector<std::pair<int, int>>;

// 頂点ごとに0、1/2、1を割り当てる。二部グラフへの変換は使わない。
int exhaustive(int n, const Edges &edges)
{
    int states = 1;
    for (int i = 0; i < n; ++i)
    {
        states *= 3;
    }
    int best = 2 * n;
    std::vector<int> x(n);
    for (int state = 0; state < states; ++state)
    {
        int digits = state, total = 0;
        for (auto &value : x)
        {
            value = digits % 3;
            total += value;
            digits /= 3;
        }
        if (total < best && std::all_of(edges.begin(), edges.end(), [&](const auto &edge)
                                         {
                                             return x[edge.first] + x[edge.second] >= 2;
                                         }))
        {
            best = total;
        }
    }
    return best;
}

void check(int n, const Edges &edges, int expected)
{
    const auto result = sirkit::minimum_fractional_vertex_cover(n, edges);
    const auto &x = result.twice_vertex;
    const auto &y = result.twice_edge;
    assert(result.twice_size == expected);
    assert(sirkit::fractional_vertex_cover_twice_size(n, edges) == expected);
    assert(x.size() == static_cast<std::size_t>(n) && y.size() == edges.size());
    assert(std::accumulate(x.begin(), x.end(), 0) == expected);
    assert(std::accumulate(y.begin(), y.end(), 0) == expected);
    std::vector<int> used(n);
    for (std::size_t i = 0; i < edges.size(); ++i)
    {
        const auto [u, v] = edges[i];
        assert(x[u] + x[v] >= 2 && y[i] >= 0 && y[i] <= 2);
        assert(y[i] == 0 || x[u] + x[v] == 2);
        used[u] += y[i];
        used[v] += y[i]; // 自己ループは同じ頂点に2回加算する。
    }
    for (int v = 0; v < n; ++v)
    {
        assert(0 <= x[v] && x[v] <= 2 && used[v] <= 2);
        assert(x[v] == 0 || used[v] == 2);
    }
}

void small_graphs()
{
    for (int n = 0; n <= 5; ++n)
    {
        Edges possible;
        for (int u = 0; u < n; ++u)
        {
            for (int v = u + (n == 5); v < n; ++v)
            {
                possible.emplace_back(u, v);
            }
        }
        for (unsigned mask = 0; mask < (1U << possible.size()); ++mask)
        {
            Edges edges;
            for (std::size_t i = 0; i < possible.size(); ++i)
            {
                if ((mask >> i) & 1U)
                {
                    edges.push_back(possible[i]);
                }
            }
            check(n, edges, exhaustive(n, edges));
        }
    }
    std::mt19937 rng(461);
    for (int trial = 0; trial < 750; ++trial)
    {
        const int n = 1 + static_cast<int>(rng() % 8);
        Edges edges(rng() % 23);
        for (auto &[u, v] : edges)
        {
            u = static_cast<int>(rng() % n);
            v = static_cast<int>(rng() % n);
        }
        const auto expected = exhaustive(n, edges);
        check(n, edges, expected);
        std::reverse(edges.begin(), edges.end());
        for (auto &[u, v] : edges)
        {
            std::swap(u, v);
        }
        check(n, edges, expected);
    }
}

template <class Exception>
void reject(int n, const Edges &edges)
{
    try
    {
        (void)sirkit::minimum_fractional_vertex_cover(n, edges);
        assert(false);
    }
    catch (const Exception &)
    {
    }
    try
    {
        (void)sirkit::fractional_vertex_cover_twice_size(n, edges);
        assert(false);
    }
    catch (const Exception &)
    {
    }
}

void reductions()
{
    // 初めに選んだ自己ループでは隣の辺を覆えない。次数1の端点からやり直す。
    check(2, {{0, 0}, {0, 1}}, 2);
    // 奇閉路、平行辺2本、自己ループ、孤立点を混ぜる。
    check(7, {{0, 1}, {1, 2}, {2, 0}, {3, 4}, {4, 3}, {5, 5}}, 6);
    // パスの中央から選ぶと失敗する。両端から縮約した後も、次数3の頂点が残る。
    check(8, {{1, 2}, {0, 1}, {2, 3}, {3, 4}, {4, 5}, {5, 6}, {6, 4}, {4, 4}, {5, 6}}, 7);
    for (const int n : {4096, 4097})
    {
        Edges edges;
        for (int u = 0; u < n; ++u)
        {
            edges.emplace_back(u, u);
        }
        for (int u = 0; u < n / 2; ++u)
        {
            edges.emplace_back(u, u + 1);
        }
        check(n, edges, n);
        edges.emplace_back(0, 1);
        check(n, edges, n);
#ifndef SKIP_RUNTIME_CHECKS
        edges.emplace_back(0, n);
        reject<std::out_of_range>(n, edges);
#endif
    }
}

void large_graphs()
{
    constexpr int kN = 50'000;
    check(kN, {}, 0);
    Edges edges;
    for (int v = 1; v < kN; ++v)
    {
        edges.emplace_back(v - 1, v);
    }
    edges.emplace_back(kN - 1, 0);
    check(kN, edges, kN);
    edges.clear();
    for (int v = 1; v < kN; ++v)
    {
        edges.emplace_back(0, v);
    }
    check(kN, edges, 2);
    edges.emplace_back(1, 2);
    check(kN, edges, 4);
    check(kN, Edges(kN, {3, 3}), 1);
    // 内側から辺を与えた長いパス。両端を残す貪欲解から反復的に縮約する。
    edges.clear();
    for (int parity : {1, 0})
    {
        for (int u = parity; u + 1 < kN; u += 2)
        {
            edges.emplace_back(u, u + 1);
        }
    }
    check(kN, edges, kN);
}
} // namespace

int main()
{
    small_graphs();
    reductions();
    check(3, {{0, 0}, {0, 0}, {2, 2}}, 2);
    check(5, {{1, 0}, {0, 1}, {0, 1}, {2, 3}, {3, 4}, {4, 2}}, 5);
    reject<std::length_error>(-1, {});
    assert(sirkit::fractional_vertex_cover_twice_size(std::numeric_limits<int>::max(), {}) == 0);
#ifndef SKIP_RUNTIME_CHECKS
    reject<std::out_of_range>(1, {{-1, 0}});
    reject<std::out_of_range>(1, {{0, -1}});
    reject<std::out_of_range>(1, {{0, 1}});
    reject<std::out_of_range>(1, {{1, 0}});
    reject<std::out_of_range>(0, {{0, 0}});
#endif
    large_graphs();
}
