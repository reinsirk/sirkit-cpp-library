// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Simple_Cycle_Counts.cpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
using Edge = std::pair<int, int>;
using Edges = std::vector<Edge>;
using sirkit::simple_cycle_counts_by_length;
constexpr int kMod = 998244353;
constexpr int kMax = std::numeric_limits<int>::max();

template <class Exception, class Operation>
void must_throw(Operation operation)
{
    bool caught = false;
    try
    {
        operation();
    }
    catch (const Exception &)
    {
        caught = true;
    }
    assert(caught);
}

void check_bounds()
{
    assert((simple_cycle_counts_by_length(0, {}) == std::vector<int>{0}));
    assert((simple_cycle_counts_by_length(1, Edges{{0, 0}, {0, 0}}) == std::vector<int>{0, 0}));
    assert((simple_cycle_counts_by_length(2, Edges(6, {1, 0}), 6) == std::vector<int>{0, 0, 3}));
    for (int n : {-1, 21, kMax})
    {
        must_throw<std::length_error>([&]
                                      {
                                          simple_cycle_counts_by_length(n, {});
                                      });
    }
    for (int mod : {-1, 0, std::numeric_limits<int>::min()})
    {
        must_throw<std::invalid_argument>([&]
                                          {
                                              simple_cycle_counts_by_length(0, {}, mod);
                                          });
    }
#ifndef SKIP_RUNTIME_CHECKS
    for (int bad : {-1, 3})
    {
        for (auto e : {Edge{bad, 0}, Edge{1, bad}, Edge{bad, bad}})
        {
            must_throw<std::out_of_range>([&]
                                          {
                                              simple_cycle_counts_by_length(3, Edges{{0, 1}, {1, 1}, e}, 1);
                                          });
        }
    }
    must_throw<std::out_of_range>([]
                                  {
                                      simple_cycle_counts_by_length(0, Edges{{0, 0}});
                                  });
#endif
}

// A set of at least two edges is a cycle iff all incident vertices have
// degree two and together form one connected component.
std::vector<int> edge_subsets(int n, const Edges &edges)
{
    assert(n <= 8 && edges.size() <= 16);
    std::vector<int> count(n + 1);
    for (unsigned s = 1; s < (1U << edges.size()); ++s)
    {
        const int k = std::popcount(s);
        if (k < 2 || k > n)
        {
            continue;
        }
        std::array<int, 8> degree{};
        std::array<unsigned, 8> neighbors{};
        unsigned vertices = 0;
        for (auto bits = s; bits; bits &= bits - 1)
        {
            const auto [u, v] = edges[std::countr_zero(bits)];
            ++degree[u];
            ++degree[v];
            neighbors[u] |= 1U << v;
            neighbors[v] |= 1U << u;
            vertices |= (1U << u) | (1U << v);
        }
        if (std::count(degree.begin(), degree.end(), 2) != k)
        {
            continue;
        }
        unsigned reached = 0, pending = vertices & (0U - vertices);
        while (pending)
        {
            const int u = std::countr_zero(pending);
            reached |= 1U << u;
            pending = (pending | neighbors[u]) & ~reached;
        }
        if (reached == vertices)
        {
            ++count[k];
        }
    }
    return count;
}

void check_small(int n, const Edges &edges)
{
    const auto exact = edge_subsets(n, edges);
    assert(simple_cycle_counts_by_length(n, edges) == exact);
    for (int mod : {1, 2, 4, 6, 7, 13})
    {
        auto expected = exact;
        for (auto &x : expected)
        {
            x %= mod;
        }
        assert(simple_cycle_counts_by_length(n, edges, mod) == expected);
    }
}

void check_subsets()
{
    for (const auto &[n, radix, graphs] : {std::array{4, 3, 729}, std::array{5, 2, 1024}})
    {
        for (int i = 0; i < graphs; ++i)
        {
            int mask = i;
            Edges edges;
            for (int u = 0; u < n; ++u)
            {
                for (int v = 0; v < u; ++v)
                {
                    for (int j = 0; j < mask % radix; ++j)
                    {
                        edges.emplace_back(u, v);
                    }
                    mask /= radix;
                }
            }
            check_small(n, edges);
        }
    }
    std::mt19937 rng(58274);
    for (int t = 0; t < 400; ++t)
    {
        const int n = 1 + rng() % 8;
        Edges edges(rng() % 14);
        for (auto &[u, v] : edges)
        {
            u = static_cast<int>(rng() % n);
            v = static_cast<int>(rng() % n);
        }
        check_small(n, edges);
    }
}

// Start at the smallest vertex and require the first neighbor to be smaller
// than the last. This independent DFS never divides a residue by two.
std::vector<int> ordered_dfs(int n, const Edges &edges, int mod)
{
    std::vector<int> result(n + 1);
    std::vector<std::vector<int>> weight(n, std::vector<int>(n));
    for (const auto &[u, v] : edges)
    {
        if (u != v)
        {
            result[2] = static_cast<int>((std::int64_t{result[2]} + weight[u][v]) % mod);
            ++weight[u][v];
            ++weight[v][u];
        }
    }
    std::vector<bool> used(n);
    for (int first = 0; first < n; ++first)
    {
        const auto dfs = [&](auto &&self, int second, int u, int length, std::int64_t ways) -> void
        {
            if (second < u)
            {
                result[length] = static_cast<int>((result[length] + ways * weight[u][first]) % mod);
            }
            used[u] = true;
            for (int v = first + 1; v < n; ++v)
            {
                if (!used[v] && weight[u][v])
                {
                    self(self, second, v, length + 1, ways * weight[u][v] % mod);
                }
            }
            used[u] = false;
        };
        for (int v = first + 1; v < n; ++v)
        {
            if (weight[first][v])
            {
                dfs(dfs, v, v, 2, weight[first][v] % mod);
            }
        }
    }
    return result;
}

void check_weighted()
{
    std::mt19937 rng(13360);
    for (int trial = 0; trial < 100; ++trial)
    {
        const int n = 3 + rng() % 7;
        Edges edges;
        for (int u = 0; u < n; ++u)
        {
            for (int v = 0; v < u; ++v)
            {
                if (rng() % 2)
                {
                    edges.insert(edges.end(), 1 + rng() % 9, Edge{u, v});
                }
            }
        }
        for (int mod : {2, 6, 23, kMod, kMax - 1, kMax})
        {
            const auto expected = ordered_dfs(n, edges, mod);
            assert(simple_cycle_counts_by_length(n, edges, mod) == expected);
        }
    }
    for (int multiplicity : {200000, 1048575, 1048576, 1048577})
    {
        Edges edges(multiplicity, {0, 1});
        for (int u = 2; u < 8; ++u)
        {
            for (int v = 0; v < u; ++v)
            {
                edges.insert(edges.end(), 1 + rng() % 8, Edge{u, v});
            }
        }
        std::shuffle(edges.begin(), edges.end(), rng);
        for (int mod : {2, 6, kMod, kMax - 1, kMax})
        {
            const auto expected = ordered_dfs(8, edges, mod);
            assert(simple_cycle_counts_by_length(8, edges, mod) == expected);
        }
    }
    // All edges have a common factor with the modulus. Long path products vanish.
    Edges common;
    for (int i = 1; i < 8; ++i)
    {
        for (int j = 0; j < i; ++j)
        {
            common.insert(common.end(), 2 + 4 * ((i + j) % 3), Edge{i, j});
        }
    }
    for (int mod : {4, 8, 16, 32, 256})
    {
        assert(simple_cycle_counts_by_length(8, common, mod) == ordered_dfs(8, common, mod));
    }
    // Two overlapping complete subgraphs and a bridge to a parallel pair.
    Edges edges;
    for (int u = 0; u < 7; ++u)
    {
        for (int v = u + 1; v < 7; ++v)
        {
            if (u >= 3 || v <= 3)
            {
                edges.emplace_back(u, v);
            }
        }
    }
    edges.insert(edges.end(), {{6, 7}, {7, 8}, {8, 7}, {8, 8}});
    assert(simple_cycle_counts_by_length(10, edges) == ordered_dfs(10, edges, kMod));
    // A degree-two vertex attached to a dense block and repeated vertices with equal weights.
    edges = {{0, 9}, {1, 9}};
    for (int i = 1; i < 9; ++i)
    {
        for (int j = 0; j < i; ++j)
        {
            edges.emplace_back(i, j);
        }
    }
    assert(simple_cycle_counts_by_length(10, edges, 6) == ordered_dfs(10, edges, 6));
}

void check_large()
{
    // The number of labelled cycles of length k in K_20 is (20)_k/(2k).
    for (int p : {1, 1052})
    {
        Edges edges;
        for (int u = 1; u < 20; ++u)
        {
            for (int v = 0; v < u; ++v)
            {
                edges.insert(edges.end(), p, Edge{u, v});
            }
        }
        for (int mod : {2, 6, 1000, kMod, kMax - 1, kMax})
        {
            std::vector<int> expected(21);
            expected[2] = static_cast<int>(std::int64_t{190} * p * (p - 1) / 2 % mod);
            std::int64_t paths = 1, power = 1;
            for (int k = 1; k <= 20; ++k)
            {
                paths *= 21 - k;
                power = power * p % mod;
                if (k > 2)
                {
                    expected[k] = static_cast<int>((paths / (2 * k) % mod) * power % mod);
                }
            }
            assert(simple_cycle_counts_by_length(20, edges, mod) == expected);
        }
    }
    // With (u+1)(v+1) copies, every ordering of a fixed subset has the same
    // multiplicity. Its product of squared weights is an elementary symmetric term.
    constexpr int mod = kMax - 1;
    std::vector<int> expected(21);
    std::array<std::int64_t, 21> elementary{1};
    Edges weighted;
    for (int u = 0; u < 20; ++u)
    {
        for (int k = u + 1; k > 0; --k)
        {
            elementary[k] = (elementary[k] + elementary[k - 1] * (u + 1) * (u + 1)) % mod;
        }
        for (int v = 0; v < u; ++v)
        {
            const int copies = (u + 1) * (v + 1);
            weighted.insert(weighted.end(), copies, {u, v});
            expected[2] += copies * (copies - 1) / 2;
        }
    }
    std::int64_t permutations = 1;
    for (int k = 3; k <= 20; ++k)
    {
        if (k > 3)
        {
            permutations = permutations * (k - 1) % mod;
        }
        expected[k] = static_cast<int>(elementary[k] * permutations % mod);
    }
    assert(simple_cycle_counts_by_length(20, weighted, mod) == expected);
    // Verify saturated and zero residues while keeping the cycle length fixed.
    Edges ring;
    for (int i = 0; i < 20; ++i)
    {
        ring.insert(ring.end(), 10000, Edge{i, (i + 1) % 20});
    }
    for (int mod : {2, 5000, 10000, kMod, kMax})
    {
        std::vector<int> expected(21);
        expected[2] = 20 * 10000 * 9999 / 2 % mod;
        std::int64_t paths = 1;
        for (int i = 0; i < 20; ++i)
        {
            paths = paths * 10000 % mod;
        }
        expected[20] = static_cast<int>(paths);
        assert(simple_cycle_counts_by_length(20, ring, mod) == expected);
    }
}
} // namespace

int main(int argc, char **argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "invalid")
    {
        static_cast<void>(simple_cycle_counts_by_length(-1, {}));
        return 1;
    }
    check_bounds();
    check_subsets();
    check_weighted();
    check_large();
}
