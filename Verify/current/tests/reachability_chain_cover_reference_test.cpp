// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Reachability_Chain_Cover.cpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <stdexcept>
#include <random>
#include <utility>
#include <vector>

namespace
{
using Edge = std::pair<int, int>;

void check(int n, const std::vector<Edge> &arcs)
{
    std::vector reach(n, std::vector<bool>(n));
    for (const auto &[u, v] : arcs)
    {
        reach[u][v] = true;
    }
    for (int v = 0; v < n; ++v)
    {
        reach[v][v] = true;
    }
    for (int k = 0; k < n; ++k)
    {
        for (int u = 0; u < n; ++u)
        {
            for (int v = 0; v < n; ++v)
            {
                reach[u][v] = reach[u][v] || (reach[u][k] && reach[k][v]);
            }
        }
    }

    const auto cover = sirkit::minimum_reachability_chain_cover(n, arcs);
    std::vector<bool> seen(n);
    for (const auto &chain : cover)
    {
        assert(!chain.empty());
        for (std::size_t i = 0; i < chain.size(); ++i)
        {
            assert(!seen[chain[i]]);
            seen[chain[i]] = true;
            if (i != 0)
            {
                assert(reach[chain[i - 1]][chain[i]]);
            }
        }
    }
    assert(std::ranges::all_of(seen,
                               [](bool used)
                               {
                                   return used;
                               }));

    // どの2頂点も比較可能な集合だけを1チェーンとして選び、全部分集合を調べる。
    const unsigned subsets = 1U << n;
    std::vector<bool> allowed(subsets, true);
    for (unsigned mask = 1; mask < subsets; ++mask)
    {
        for (int u = 0; u < n; ++u)
        {
            for (int v = u + 1; v < n; ++v)
            {
                if ((mask & (1U << u)) && (mask & (1U << v)) && !reach[u][v] && !reach[v][u])
                {
                    allowed[mask] = false;
                }
            }
        }
    }

    std::vector<int> best(subsets, n);
    best[0] = 0;
    for (unsigned mask = 1; mask < subsets; ++mask)
    {
        for (unsigned remaining = mask; remaining != 0; remaining = (remaining - 1) & mask)
        {
            if (allowed[remaining])
            {
                best[mask] = std::min(best[mask], 1 + best[mask ^ remaining]);
            }
        }
    }
    assert(cover.size() == static_cast<std::size_t>(best.back()));
    assert(sirkit::minimum_reachability_chain_count(n, arcs) == best.back());
    const auto proof = sirkit::reachability_chain_certificate(n, arcs);
    assert(proof.chains == cover);
    assert(proof.antichain == sirkit::maximum_reachability_antichain(n, arcs));
    assert(proof.antichain.size() == cover.size());
    for (std::size_t i = 0; i < proof.antichain.size(); ++i)
    {
        const int u = proof.antichain[i];
        assert(0 <= u && u < n);
        for (std::size_t j = 0; j < i; ++j)
        {
            const int v = proof.antichain[j];
            assert(!reach[u][v] && !reach[v][u]);
        }
    }
}
// With disjoint chains and an equally large antichain, no smaller cover
// is possible. Check both using independent transitive closure.
void check_certificate(int n, const std::vector<Edge> &arcs)
{
    using Mask = std::uint64_t;
    std::vector<Mask> reach(n);
    for (int i = 0; i < n; ++i)
    {
        reach[i] = Mask{1} << i;
    }
    for (auto [u, v] : arcs)
    {
        reach[u] |= Mask{1} << v;
    }
    for (int k = 0; k < n; ++k)
    {
        for (auto &r : reach)
        {
            if ((r >> k) & 1)
            {
                r |= reach[k];
            }
        }
    }
    const auto [chains, anti] = sirkit::reachability_chain_certificate(n, arcs);
    assert(anti.size() == chains.size());
    Mask seen = 0;
    for (const auto &chain : chains)
    {
        assert(!chain.empty());
        Mask possible = ~Mask{};
        for (const int v : chain)
        {
            assert(0 <= v && v < n);
            const auto bit = Mask{1} << v;
            assert((possible & bit) && !(seen & bit));
            seen |= bit;
            possible = reach[v];
        }
    }
    assert(seen == (~Mask{} >> (64 - n)));
    Mask chosen = 0;
    for (int v : anti)
    {
        assert(0 <= v && v < n);
        assert((chosen >> v & 1) == 0);
        chosen |= Mask{1} << v;
    }
    for (int v : anti)
    {
        assert((reach[v] & chosen) == (Mask{1} << v));
    }
}

void shared_paths()
{
    // Consecutive exits share a long prefix. At the end, many incoming
    // choices point into an exhausted branch.
    constexpr int width = 2000;
    constexpr int spine = 3000;
    std::vector<Edge> arcs;
    for (int i = 0; i < width; ++i)
    {
        arcs.emplace_back(i, width);
    }
    for (int i = 1; i < spine; ++i)
    {
        arcs.emplace_back(width + i - 1, width + i);
    }
    for (int i = 0; i < width; ++i)
    {
        arcs.emplace_back(width + (i + 1) * spine / width - 1, width + spine + i);
    }
    assert(sirkit::minimum_reachability_chain_count(2 * width + spine, arcs) == width);
    std::reverse(arcs.begin(), arcs.end());
    for (auto &[u, v] : arcs)
    {
        std::swap(u, v);
    }
    assert(sirkit::minimum_reachability_chain_count(2 * width + spine, arcs) == width);
}
// For these larger DAGs the input order is topological. Propagate bit sets
// backwards without relying on the matching algorithm or its coloring.
void check_large_dag(int n, const std::vector<Edge> &arcs)
{
    const int words = (n + 63) / 64;
    std::vector<std::vector<int>> graph(n);
    for (auto [u, v] : arcs)
    {
        assert(u < v);
        graph[u].push_back(v);
    }
    std::vector reach(n, std::vector<std::uint64_t>(words));
    for (int i = n; i-- > 0;)
    {
        reach[i][i / 64] |= std::uint64_t{1} << (i % 64);
        for (int v : graph[i])
        {
            for (int j = 0; j < words; ++j)
            {
                reach[i][j] |= reach[v][j];
            }
        }
    }
    auto can = [&](int x, int y)
    {
        return (reach[x][y / 64] >> (y % 64)) & 1;
    };
    auto [chains, anti] = sirkit::reachability_chain_certificate(n, arcs);
    assert(chains.size() == anti.size());
    std::vector<bool> seen(n);
    for (auto &path : chains)
    {
        assert(!path.empty());
        int previous = -1;
        for (int v : path)
        {
            assert(v >= 0 && v < n && !seen[v]);
            assert(previous < 0 || can(previous, v));
            seen[v] = true;
            previous = v;
        }
    }
    assert(std::count(seen.begin(), seen.end(), true) == n);
    for (std::size_t i = 0; i < anti.size(); ++i)
    {
        assert(0 <= anti[i] && anti[i] < n);
        for (std::size_t j = 0; j < i; ++j)
        {
            assert(!can(anti[i], anti[j]) && !can(anti[j], anti[i]));
        }
    }
}

void layered_paths()
{
    // Reassignment through a high-degree common transit vertex. Repeated
    // scans run out of budget and matching must resume on the remaining graph.
    {
        constexpr int w = 256;
        const int hub = 3 * w;
        std::vector<Edge> e;
        for (int i = 0; i < w; ++i)
        {
            e.emplace_back(i, 2 * w + i);
            e.emplace_back(i, 2 * w + (i + 1) % w);
            e.emplace_back(w + i, 2 * w + i);
            e.emplace_back(w + i, hub);
            e.emplace_back(hub, hub + 1 + i);
        }
        check_large_dag(4 * w + 1, e);
    }
    // Dense rows with short and long reassignments. Some destinations
    // have already been reached in an earlier layer.
    {
        constexpr int n = 512;
        std::mt19937 rng(1);
        std::vector<Edge> arcs;
        for (int k = 0; k < 128 * n; ++k)
        {
            int u = rng() % n, v = rng() % n;
            if (u != v)
            {
                arcs.emplace_back(std::min(u, v), std::max(u, v));
            }
        }
        check_large_dag(n, arcs);
    }
    {
        constexpr int diamonds = 96;
        constexpr int width = 300;
        std::vector<Edge> arcs;
        for (int i = 0; i < width; ++i)
        {
            arcs.emplace_back(i, width);
        }
        for (int i = 0; i < diamonds; ++i)
        {
            int a = width + 3 * i;
            arcs.insert(arcs.end(), {{a, a + 1}, {a, a + 2}, {a + 1, a + 3}, {a + 2, a + 3}});
        }
        int last = width + 3 * diamonds;
        for (int i = 0; i < width; ++i)
        {
            arcs.emplace_back(last, last + 1 + i);
        }
        check_large_dag(last + width + 1, arcs);
    }
}
} // namespace

int main()
{
    check(0, {});
    check(6, {});
    check(5, {{4, 3}, {3, 2}, {2, 1}, {1, 0}});
    check(6, {{0, 1}, {1, 2}, {2, 1}, {3, 4}, {5, 4}});
    check(7, {{0, 2}, {1, 2}, {2, 3}, {3, 4}, {4, 5}, {4, 6}});
    check(7, {{0, 2}, {1, 2}, {2, 3}, {3, 4}, {3, 5}, {5, 6}, {6, 5}});
    check(8, {{0, 1}, {1, 2}, {2, 0}, {1, 3}, {1, 3}, {2, 3}, {3, 4}, {4, 4}, {6, 7}});
    std::mt19937 rng(51233);
    for (int trial = 0; trial < 930; ++trial)
    {
        const int n = 1 + rng() % 8;
        const int m = rng() % 20;
        std::vector<Edge> arcs;
        for (int i = 0; i < m; ++i)
        {
            int u = rng() % n, v = rng() % n;
            if (trial % 2 != 0 && u > v)
            {
                std::swap(u, v);
            }
            arcs.emplace_back(u, v);
        }
        check(n, arcs);
    }

    // 消費済みの組を別の探索が誤って使い回した場合を検出する。
    check_certificate(20, {{4, 12}, {12, 17}, {8, 12}, {3, 11},  {0, 16},  {15, 17}, {2, 11},
                           {9, 18}, {0, 19},  {1, 6},  {15, 16}, {13, 19}, {2, 18},  {4, 18},
                           {7, 10}, {7, 14},  {3, 12}, {8, 10},  {3, 5},   {1, 5}});
    check_certificate(14, {{0, 4},
                           {1, 4},
                           {2, 5},
                           {3, 5},
                           {4, 6},
                           {4, 7},
                           {4, 8},
                           {4, 9},
                           {5, 6},
                           {5, 7},
                           {5, 8},
                           {5, 9},
                           {6, 10},
                           {6, 11},
                           {6, 12},
                           {6, 13}});
    shared_paths();
    layered_paths();
    for (int trial = 0; trial < 650; ++trial)
    {
        const int n = 20 + static_cast<int>(rng() % 45);
        std::vector<Edge> arcs;
        const int m = n + static_cast<int>(rng() % (4 * n));
        for (int i = 0; i < m; ++i)
        {
            int u = static_cast<int>(rng() % n);
            int v = static_cast<int>(rng() % n);
            if (u > v)
            {
                std::swap(u, v);
            }
            arcs.emplace_back(u, v);
        }
        check_certificate(n, arcs);
    }
    bool size_rejected = false;
    try
    {
        (void)sirkit::minimum_reachability_chain_cover(-1, {});
    }
    catch (const std::length_error &)
    {
        size_rejected = true;
    }
    assert(size_rejected);

#ifndef SKIP_RUNTIME_CHECKS
    for (auto edge : std::vector<Edge>{{0, 1}, {0, -1}, {1, 0}, {-1, 0}})
    {
        bool vertex_rejected = false;
        try
        {
            (void)sirkit::minimum_reachability_chain_cover(1, std::vector<Edge>{edge});
        }
        catch (const std::out_of_range &)
        {
            vertex_rejected = true;
        }
        assert(vertex_rejected);
    }
#endif
}
