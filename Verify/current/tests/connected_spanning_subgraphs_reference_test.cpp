// SPDX-License-Identifier: CC0-1.0
#include "Graph/Connected_Spanning_Subgraphs.cpp"

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Edge = std::pair<int, int>;
using Word = std::uint32_t;
using Wide = std::uint64_t;
constexpr Word kMod = 998244353;
constexpr Word kMax = std::numeric_limits<Word>::max();

// 頂点集合ごとに、その中の辺の部分集合をすべて試す。
// 連結性は選んだ辺を使った到達可能性で判定する。
template <Word Mod = kMod>
void compare(int n, const std::vector<Edge> &edges, const std::vector<Word> &weights = {})
{
    const sirkit::ConnectedSpanningSubgraphs<Mod> table(n, edges, weights);
    const Word size = Word{1} << n;
    std::vector<std::vector<Word>> expected(n, std::vector<Word>(size));
    for (Word mask = 0; mask < size; ++mask)
    {
        std::vector<std::size_t> inside;
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            const auto [a, b] = edges[i];
            if ((mask >> a & 1U) && (mask >> b & 1U))
            {
                inside.push_back(i);
            }
        }
        Wide all = 0, connected = 0;
        for (Word choice = 0; choice < (Word{1} << inside.size()); ++choice)
        {
            Wide product = 1;
            std::vector<Word> reach(n);
            for (int i = 0; i < n; ++i)
            {
                reach[i] = Word{1} << i;
            }
            for (std::size_t i = 0; i < inside.size(); ++i)
            {
                if (choice >> i & 1U)
                {
                    const auto [u, v] = edges[inside[i]];
                    reach[u] |= Word{1} << v;
                    reach[v] |= Word{1} << u;
                    product = product * (weights.empty() ? 1 : weights[inside[i]]) % Mod;
                }
            }
            for (int via = 0; via < n; ++via)
            {
                for (auto &seen : reach)
                {
                    if (seen >> via & 1U)
                    {
                        seen |= reach[via];
                    }
                }
            }
            all += product;
            if (mask && reach[std::countr_zero(mask)] == mask)
            {
                connected += product;
            }
            if (mask == size - 1)
            {
                for (int v = 0; v < n; ++v)
                {
                    auto &value = expected[v][reach[v]];
                    value = static_cast<Word>((value + product) % Mod);
                }
            }
        }
        assert(table.all(mask) == all % Mod);
        assert(table.connected(mask) == connected % Mod);
    }
    for (int v = 0; v < n; ++v)
    {
        assert(table.component_distribution(v) == expected[v]);
    }
}

void small()
{
    compare(0, {});
    compare(1, {});
    compare(3, {{0, 1}, {2, 2}}, {kMod - 1, kMod - 1});
    compare(1, {{0, 0}, {0, 0}}, {2, 5});
    compare(3, {{1, 0}, {0, 1}, {2, 2}, {2, 1}}, {2, 3, 5, 7});
    compare<4>(3, {{1, 1}, {1, 0}, {2, 0}, {2, 1}}, {3, 1, 1, 3});
    compare<2>(4, {{0, 1}, {1, 2}, {0, 2}, {3, 0}});
    compare<kMax>(4, {{1, 0}, {0, 1}, {1, 1}, {0, 2}, {3, 0}, {2, 3}}, {kMax - 2, kMax - 2, kMax - 1, kMax, kMax - 2, kMax - 1});
    // 2 本の平行辺を一つ以上選ぶ場合の重みが 0。辺自体の重みは 0 でない。
    compare<8>(4, {{0, 1}, {1, 0}, {0, 2}, {1, 3}}, {2, 2, 1, 5});

    std::vector<Edge> simple;
    for (int u = 0; u < 5; ++u)
    {
        for (int v = 0; v < u; ++v)
        {
            simple.emplace_back(u, v);
        }
    }
    for (Word mask = 0; mask < (Word{1} << simple.size()); ++mask)
    {
        std::vector<Edge> edges;
        for (std::size_t i = 0; i < simple.size(); ++i)
        {
            if (mask >> i & 1U)
            {
                edges.push_back(simple[i]);
            }
        }
        compare(5, edges);
    }
    std::mt19937 random(213);
    for (int t = 0; t < 300; ++t)
    {
        const int n = 1 + static_cast<int>(random() % 6);
        const int m = static_cast<int>(random() % 11);
        std::vector<Edge> edges;
        std::vector<Word> weights;
        for (int i = 0; i < m; ++i)
        {
            edges.emplace_back(random() % n, random() % n);
            weights.push_back(random());
        }
        compare(n, edges, weights);
        compare<kMax>(n, edges, weights);
        compare<12>(n, edges, weights);
    }
}

void dense()
{
    // 完全グラフでは頂点集合の大きさだけで結果が決まる。二項係数で一括して数える。
    constexpr int kSize = 17;
    std::array<Wide, kSize + 1> all{1}, connected{}, binomial{1};
    std::vector<Edge> edges;
    for (int k = 1; k <= kSize; ++k)
    {
        for (int v = 0; v + 1 < k; ++v)
        {
            edges.emplace_back(v, k - 1);
        }
        all[k] = (all[k - 1] << (k - 1)) % kMod;
        connected[k] = all[k];
        for (int s = 1; s < k; ++s)
        {
            const auto part = binomial[s - 1] * connected[s] % kMod * all[k - s] % kMod;
            connected[k] = (connected[k] + kMod - part) % kMod;
        }
        for (int i = k; i > 0; --i)
        {
            binomial[i] += binomial[i - 1];
        }
    }

    const sirkit::ConnectedSpanningSubgraphs<> graph(kSize, edges);
    const auto dist = graph.component_distribution(kSize - 1);
    for (Word mask = 0; mask < (1U << kSize); ++mask)
    {
        const int count = std::popcount(mask);
        assert(graph.all(mask) == all[count]);
        assert(graph.connected(mask) == connected[count]);
        assert(dist[mask] == ((mask >> (kSize - 1)) ? connected[count] * all[kSize - count] % kMod : 0));
    }

    // 小さい方の 10 頂点は完全グラフ。頂点 10 の接続先を 3, 4, 5 個にすると、
    // 寄与のある集合の割合が 7/8, 15/16, 31/32 になり、切り替え前後を通る。
    constexpr Word kTop = 1U << 10;
    std::vector<Edge> prefix(edges.begin(), edges.begin() + 45);
    for (int degree = 1; degree <= 5; ++degree)
    {
        prefix.emplace_back(10, degree - 1);
        if (degree < 3)
        {
            continue;
        }
        const sirkit::ConnectedSpanningSubgraphs<> cut(11, prefix);
        const auto counts = cut.component_distribution(10);
        const Word neighbors = (1U << degree) - 1;
        Wide sum = 0;
        for (Word mask = 0; mask < kTop; ++mask)
        {
            sum += counts[kTop | mask];
            if ((mask & neighbors) == 0 && mask != 0)
            {
                assert(cut.connected(kTop | mask) == 0);
            }
            if ((mask & neighbors) == mask)
            {
                assert(cut.connected(kTop | mask) == connected[std::popcount(mask) + 1]);
            }
        }
        assert(sum % kMod == (all[10] << degree) % kMod);
    }
}

void weighted_dense()
{
    // 全辺が -1 の完全グラフ。大きさ k の連結な辺集合の重みの総和は (-1)^(k-1)(k-1)!。
    // 法 2^30 の上限近くの値でも、16 項ずつ正確に加算できる。
    constexpr Word kComposite = 1U << 30;
    constexpr int kSize = 12;
    std::vector<Edge> edges;
    std::array<Wide, kSize + 1> expected{};
    expected[1] = 1;
    for (int i = 1; i < kSize; ++i)
    {
        expected[i + 1] = (kComposite - expected[i]) * i % kComposite;
        for (int j = 0; j < i; ++j)
        {
            edges.emplace_back(j, i);
        }
    }
    const std::vector<Word> weights(edges.size(), kComposite - 1);
    const sirkit::ConnectedSpanningSubgraphs<kComposite> graph(kSize, edges, weights);
    const auto distribution = graph.component_distribution(4);
    for (Word mask = 0; mask < (1U << kSize); ++mask)
    {
        const int k = std::popcount(mask);
        assert(graph.connected(mask) == expected[k]);
        assert(graph.all(mask) == (k <= 1 ? 1U : 0U));
        assert(distribution[mask] == ((mask >> 4 & 1U) && k >= kSize - 1 ? expected[k] : 0));
    }
}

template <Word Mod>
void dense_reference(bool maximal)
{
    // 16 * (2^30 - 1)^2 + (2^30 - 1) < 2^64。法が 2^30 だと 64 ビットでの
    // 周回が答えに現れないので、その前後の法でも公式解説の引き算と照合する。
    constexpr int kSize = 12;
    constexpr Word kLimit = 1U << kSize;
    std::mt19937 random(100213);
    std::vector<Edge> edges;
    std::vector<Word> weights;
    for (int i = 0; i < kSize; ++i)
    {
        for (int j = 0; j < i; ++j)
        {
            edges.emplace_back(i, j);
            weights.push_back(maximal ? Mod - 1 : static_cast<Word>(random()));
        }
    }
    for (const Edge &e : {Edge{3, 3}, Edge{10, 10}, Edge{11, 11}, Edge{2, 9}})
    {
        edges.push_back(e);
        weights.push_back(maximal ? 2 : static_cast<Word>(random()));
    }

    const sirkit::ConnectedSpanningSubgraphs<Mod> graph(kSize, edges, weights);
    std::vector<Wide> total(kLimit, 1), connected(kLimit);
    for (Word mask = 1; mask < kLimit; ++mask)
    {
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            const auto [u, v] = edges[i];
            if ((mask >> u & 1U) && (mask >> v & 1U))
            {
                total[mask] = total[mask] * (Wide{weights[i]} + 1) % Mod;
            }
        }
        connected[mask] = total[mask];
        const Word rest = mask & (mask - 1);
        // 最小の頂点が属する成分の外側を列挙する。
        for (Word outside = rest; outside; outside = (outside - 1) & rest)
        {
            const Wide part = total[outside] * connected[mask ^ outside] % Mod;
            connected[mask] = (connected[mask] + Mod - part) % Mod;
        }
        assert(graph.all(mask) == total[mask]);
        assert(graph.connected(mask) == connected[mask]);
    }
    for (int root : {0, 4, 11})
    {
        const auto distribution = graph.component_distribution(root);
        for (Word mask = 0; mask < kLimit; ++mask)
        {
            const Wide count = connected[mask] * total[(kLimit - 1) ^ mask] % Mod;
            assert(distribution[mask] == ((mask >> root & 1U) ? count : 0));
        }
    }
}

template <class Error, class Action>
void expect_error(Action action)
{
    bool caught = false;
    try
    {
        action();
    }
    catch (const Error &)
    {
        caught = true;
    }
    assert(caught);
}

void invalid()
{
    using Table = sirkit::ConnectedSpanningSubgraphs<>;
    expect_error<std::length_error>([]
                                    {
                                        (void)Table(-1, {});
                                    });
    expect_error<std::length_error>([]
                                    {
                                        (void)Table(18, {});
                                    });
#ifndef SKIP_RUNTIME_CHECKS
    expect_error<std::invalid_argument>([]
                                        {
                                            (void)Table(1, {}, std::array<Word, 1>{1});
                                        });
    for (const auto &edge : {Edge{-1, 0}, Edge{2, 0}, Edge{0, -1}, Edge{0, 2}})
    {
        expect_error<std::out_of_range>([&]
                                        {
                                            (void)Table(2, std::array{edge});
                                        });
    }
    const Table graph(3, {});
    expect_error<std::out_of_range>([&]
                                    {
                                        (void)graph.connected(8);
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        (void)graph.all(kMax);
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        (void)graph.component_distribution(-1);
                                    });
    expect_error<std::out_of_range>([&]
                                    {
                                        (void)graph.component_distribution(3);
                                    });
    expect_error<std::out_of_range>([]
                                    {
                                        (void)Table(0, {}).component_distribution(0);
                                    });
#endif
}
} // namespace

int main()
{
    small();
    dense();
    weighted_dense();
    for (bool maximal : {true, false})
    {
        dense_reference<(1U << 30) - 1>(maximal);
        dense_reference<(1U << 30) + 1>(maximal);
        dense_reference<kMax>(maximal);
    }
    invalid();
}
