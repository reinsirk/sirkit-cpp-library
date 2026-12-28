// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Tree_Path_Coverage.cpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <span>
#include <stdexcept>
#include <vector>

namespace
{
using Edge = sirkit::TreePathCoverageEdge;
using Value = std::int64_t;
using sirkit::maximum_tree_path_coverage;
constexpr auto kMin = std::numeric_limits<Value>::min();
constexpr auto kMax = std::numeric_limits<Value>::max();

template <class Error, class Operation>
void must_throw(Operation operation)
{
    try
    {
        operation();
        assert(false);
    }
    catch (const Error &)
    {
    }
}

// 1本ずつ辺を除き、根と切り離された側を求める。どの頂点の部分集合がこの辺を必要とするかを直接判定する。
void compare(int n, std::vector<Edge> edges, int root, std::vector<Value> gain)
{
    const auto copy = gain;
    const auto [scores, order] = maximum_tree_path_coverage(n, edges, root, gain);
    assert(gain == copy);
    assert(static_cast<int>(order.size()) == n && scores.size() == order.size() + 1);
    if (gain.empty())
    {
        gain.resize(n);
    }
    std::vector<unsigned> separated;
    for (int i = 0; i < n - 1; ++i)
    {
        unsigned joined = 1U << root;
        for (int step = 1; step < n; ++step)
        {
            for (int j = 0; j < n - 1; ++j)
            {
                if (j == i)
                {
                    continue;
                }
                const auto &e = edges[j];
                const unsigned pair = (1U << e.from) | (1U << e.to);
                if (joined & pair)
                {
                    joined |= pair;
                }
            }
        }
        separated.push_back(~joined);
    }
    const auto evaluate = [&](unsigned chosen)
    {
        Value score = 0;
        for (int i = 0; i < n; ++i)
        {
            if (chosen >> i & 1U)
            {
                score += gain[i];
            }
        }
        for (int i = 0; i < n - 1; ++i)
        {
            if (separated[i] & chosen)
            {
                score += edges[i].weight;
            }
        }
        return score;
    };
    std::vector<Value> reference(n + 1, kMin);
    for (unsigned s = 0; s < (1U << n); ++s)
    {
        const int k = std::popcount(s);
        reference[k] = std::max(reference[k], evaluate(s));
    }
    assert(scores == reference);
    unsigned chosen = 0;
    for (int i = 0; i < n; ++i)
    {
        const int v = order[i];
        assert(0 <= v && v < n && !(chosen >> v & 1U));
        chosen |= 1U << v;
        assert(evaluate(chosen) == reference[i + 1]);
    }
    // 辺番号と端点の向きからは独立に代表を決める。
    std::reverse(edges.begin(), edges.end());
    for (auto &e : edges)
    {
        std::swap(e.from, e.to);
    }
    assert(maximum_tree_path_coverage(n, edges, root, gain).order == order);
}

void check_small()
{
    compare(0, {}, 0, {});
    compare(1, {}, 0, {-5});
    compare(4, {{0, 1, 5}, {1, 2, 2}, {1, 3, 2}}, 0, {0, 5, 3, 3});
    compare(5, {{1, 4, 0}, {2, 4, 0}, {2, 0, 0}, {0, 3, 0}}, 4, {});
    std::mt19937 rng(369);
    for (int n = 2; n <= 11; ++n)
    {
        for (int trial = 0; trial < 240; ++trial)
        {
            std::vector<Edge> edges;
            std::vector<Value> gain;
            std::vector<int> labels(n);
            std::iota(labels.begin(), labels.end(), 0);
            std::shuffle(labels.begin(), labels.end(), rng);
            for (int i = 1; i < n; ++i)
            {
                edges.push_back({labels[rng() % i], labels[i], static_cast<Value>(rng() % 8)});
            }
            if (trial % 4 != 0)
            {
                for (int i = 0; i < n; ++i)
                {
                    gain.push_back(static_cast<int>(rng() % 23) - 14);
                }
            }
            std::shuffle(edges.begin(), edges.end(), rng);
            compare(n, edges, static_cast<int>(rng() % n), gain);
        }
    }
}

void check_large()
{
    // 星なら、根以外の頂点を選ぶたびに固有の辺を1本だけ得る。
    for (const int n : {128, 129, 2048, 65537})
    {
        std::vector<Edge> star;
        std::vector<Value> rewards(n);
        std::vector<int> order(n);
        std::iota(order.begin(), order.end(), 0);
        for (int i = 1; i < n; ++i)
        {
            star.push_back({i, 0, (i % 3) * 65536});
            rewards[i] = (i % 11 - 5) * (Value{1} << 36);
        }
        auto weight = [&](int v)
        {
            return rewards[v] + (v == 0 ? 0 : star[v - 1].weight);
        };
        std::stable_sort(order.begin(), order.end(), [&](int u, int v)
                         {
                             return weight(u) > weight(v);
                         });
        auto result = maximum_tree_path_coverage(n, star, 0, rewards);
        assert(order == result.order);
        Value sum = 0;
        for (int j = 0; j < n; ++j)
        {
            sum += weight(order[j]);
            assert(result.scores[j + 1] == sum);
        }
        for (auto &e : star)
        {
            e.weight = 0;
        }
        auto same = maximum_tree_path_coverage(n, star);
        for (int i = 0; i < n; ++i)
        {
            assert(same.order[i] == i && same.scores[i + 1] == 0);
        }
    }
    const int n = 200000;
    std::vector<Edge> chain;
    for (int i = 1; i < n; ++i)
    {
        chain.push_back({i, i - 1, 1000000000});
    }
    auto result = maximum_tree_path_coverage(n, chain);
    assert(result.order.front() == n - 1);
    for (int i = 1; i <= n; ++i)
    {
        assert(result.scores[i] == (n - 1) * Value{1000000000});
    }
}

void check_bounds()
{
    const std::array two{Edge{0, 1, kMax}};
    const auto result = maximum_tree_path_coverage(2, two, 0, std::array<Value, 2>{kMax, kMin});
    assert((result.scores == std::vector<Value>{0, kMax, kMax - 1}));
    const std::array chain{Edge{0, 1}, Edge{1, 2, kMax}};
    must_throw<std::overflow_error>([&]
                                    {
                                        (void)maximum_tree_path_coverage(3, chain);
                                    });
    must_throw<std::overflow_error>([&]
                                    {
                                        (void)maximum_tree_path_coverage(2, two, 0, std::array<Value, 2>{1, 0});
                                    });
    must_throw<std::overflow_error>([&]
                                    {
                                        (void)maximum_tree_path_coverage(2, std::array{Edge{0, 1, 0}}, 0, std::array<Value, 2>{-1, kMin});
                                    });
#ifndef SKIP_RUNTIME_CHECKS
    must_throw<std::invalid_argument>([]
                                      {
                                          (void)maximum_tree_path_coverage(-1, {});
                                      });
    must_throw<std::invalid_argument>([]
                                      {
                                          (void)maximum_tree_path_coverage(2, {});
                                      });
    must_throw<std::invalid_argument>([&]
                                      {
                                          (void)maximum_tree_path_coverage(2, two, 0, std::array<Value, 1>{1});
                                      });
    for (int root : {-1, 2})
    {
        must_throw<std::out_of_range>([&]
                                      {
                                          (void)maximum_tree_path_coverage(2, two, root);
                                      });
    }
    for (const auto &e : {Edge{-1, 1}, Edge{2, 0}, Edge{0, -1}, Edge{1, 2}})
    {
        must_throw<std::out_of_range>([&]
                                      {
                                          (void)maximum_tree_path_coverage(2, std::span(&e, 1));
                                      });
    }
    for (const auto &e : {Edge{1, 1}, Edge{0, 1, -2}})
    {
        must_throw<std::invalid_argument>([&]
                                          {
                                              (void)maximum_tree_path_coverage(2, std::span(&e, 1));
                                          });
    }
    // 根以外に孤立した木がある場合と、根以外にサイクルがある場合。
    for (int root : {0, 2})
    {
        const std::array disconnected{Edge{0, 1}, Edge{1, 0}, Edge{2, 3}};
        must_throw<std::invalid_argument>([&]
                                          {
                                              (void)maximum_tree_path_coverage(4, disconnected, root);
                                          });
    }
#endif
}
}

int main()
{
    check_small();
    check_large();
    check_bounds();
}
