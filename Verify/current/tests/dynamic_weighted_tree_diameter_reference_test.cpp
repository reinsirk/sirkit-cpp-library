// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Dynamic_Weighted_Tree_Diameter.cpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Edge = sirkit::DynamicDiameterEdge;
using Tree = sirkit::DynamicWeightedTreeDiameter;
using Weight = std::int64_t;
constexpr Weight kMax = std::numeric_limits<Weight>::max();

template <class Error>
void must_throw(auto operation)
{
    try
    {
        operation();
    }
    catch (const Error &)
    {
        return;
    }
    assert(false);
}

void check(const Tree &tree, const std::vector<Edge> &edges)
{
    const int n = static_cast<int>(edges.size()) + 1;
    assert(tree.size() == n);
    std::vector<std::vector<std::pair<int, Weight>>> graph(n);
    for (int i = 0; i < n - 1; ++i)
    {
        const auto [a, b, w] = edges[i];
        assert(tree.edge_weight(i) == w);
        graph[a].emplace_back(b, w);
        graph[b].emplace_back(a, w);
    }

    // Saturating at 2^63 keeps even the next addition within uint64_t.
    constexpr std::uint64_t limit = std::uint64_t{1} << 63;
    std::uint64_t best = 0;
    std::vector<std::vector<std::uint64_t>> distance(n, std::vector<std::uint64_t>(n));
    std::vector<std::pair<int, int>> queue;
    for (int s = 0; s < n; ++s)
    {
        queue.clear();
        queue.emplace_back(s, -1);
        for (std::size_t i = 0; i < queue.size(); ++i)
        {
            const auto [v, parent] = queue[i];
            for (const auto &[u, w] : graph[v])
            {
                if (u != parent)
                {
                    distance[s][u] = std::min(limit, distance[s][v] + static_cast<std::uint64_t>(w));
                    best = std::max(best, distance[s][u]);
                    queue.emplace_back(u, v);
                }
            }
        }
    }
    if (best == limit)
    {
        must_throw<std::overflow_error>([&]
                                        {
                                            static_cast<void>(tree.diameter());
                                        });
        return;
    }
    const sirkit::DynamicDiameterResult answer = tree.diameter();
    assert(answer.length == static_cast<Weight>(best));
    assert(0 <= answer.from && answer.from < n && 0 <= answer.to && answer.to < n);
    assert(distance[answer.from][answer.to] == best);
}

void check_random()
{
    std::mt19937 rng(826197);
    for (int trial = 0; trial < 100; ++trial)
    {
        const int n = 2 + static_cast<int>(rng() % 23);
        std::vector<Edge> edges;
        for (int v = 1; v < n; ++v)
        {
            const int parent = trial % 5 == 0 ? 0 : trial % 5 == 1 ? v - 1
                                                                   : static_cast<int>(rng() % v);
            edges.push_back({parent, v, static_cast<Weight>(rng() % 5)});
            if (rng() % 2 != 0)
            {
                std::swap(edges.back().from, edges.back().to);
            }
        }
        std::shuffle(edges.begin(), edges.end(), rng);
        Tree tree(n, edges);
        check(tree, edges);
        for (int step = 0; step < 64; ++step)
        {
            const int id = static_cast<int>(rng() % edges.size());
            const Weight w = trial % 3 == 0 && step % 13 == 0 ? kMax : static_cast<Weight>(rng() % 8);
            tree.set_edge_weight(id, w);
            edges[id].weight = w;
            check(tree, edges);
        }
    }
}

void check_ownership()
{
    Tree single(1, {});
    check(single, {});
    const std::vector<Edge> edges{{1, 0, kMax}, {2, 1, 0}, {3, 2, 0}, {1, 4, 0}};
    Tree original(5, edges);
    check(original, edges);
    Tree copy(original);
    copy.set_edge_weight(1, 1);
    check(copy, {{1, 0, kMax}, {2, 1, 1}, {3, 2, 0}, {1, 4, 0}});
    single = copy;
    copy.set_edge_weight(0, kMax - 1);
    check(copy, {{1, 0, kMax - 1}, {2, 1, 1}, {3, 2, 0}, {1, 4, 0}});
    check(original, edges);
    Tree moved(std::move(single));
    assert(single.size() == 0);
    must_throw<std::logic_error>([&]
                                 {
                                     static_cast<void>(single.diameter());
                                 });
    check(moved, {{1, 0, kMax}, {2, 1, 1}, {3, 2, 0}, {1, 4, 0}});
    single = std::move(moved);
    assert(moved.size() == 0);
    single.set_edge_weight(1, 0);
    check(single, edges);
    moved = single;
    check(moved, edges);
}

void check_equal_branches()
{
    std::vector<Edge> edges{{0, 1, 0}, {0, 2, 0}, {0, 3, 0}, {0, 4, 0}, {0, 5, 0}, {0, 6, 0}};
    Tree tree(7, edges);
    check(tree, edges);
    for (Weight w : {kMax / 2, kMax / 2 + 1, Weight{0}})
    {
        for (int i = 0; i < 6; ++i)
        {
            edges[i].weight = w;
            tree.set_edge_weight(i, w);
            check(tree, edges);
        }
    }
}

void check_deep_path()
{
    constexpr int n = 100000;
    std::vector<Edge> edges;
    for (int i = 1; i < n; ++i)
    {
        edges.push_back({i - 1, i, kMax});
    }
    Tree tree(n, edges);
    must_throw<std::overflow_error>([&]
                                    {
                                        static_cast<void>(tree.diameter());
                                    });
    for (int i = n - 2; i >= 0; --i)
    {
        tree.set_edge_weight(i, 1);
        if (i != 0 && i % 1000 == 1)
        {
            must_throw<std::overflow_error>([&]
                                            {
                                                static_cast<void>(tree.diameter());
                                            });
        }
    }
    const auto result = tree.diameter();
    assert(result.length == n - 1);
    assert(std::min(result.from, result.to) == 0 && std::max(result.from, result.to) == n - 1);
}

#ifndef SKIP_RUNTIME_CHECKS
void check_failures()
{
    for (int n : {-1, 0, 2})
    {
        must_throw<std::invalid_argument>([&]
                                          {
                                              Tree tree(n, {});
                                          });
    }
    must_throw<std::invalid_argument>([]
                                      {
                                          Tree tree(1, {{0, 0, 1}});
                                      });
    must_throw<std::invalid_argument>([]
                                      {
                                          Tree tree(2, {{0, 0, 1}});
                                      });
    must_throw<std::invalid_argument>([]
                                      {
                                          Tree tree(4, {{0, 1, 2}, {1, 2, 2}, {2, 1, 2}});
                                      });
    must_throw<std::invalid_argument>([]
                                      {
                                          Tree tree(4, {{1, 2, 2}, {2, 3, 2}, {3, 1, 2}});
                                      });
    must_throw<std::invalid_argument>([]
                                      {
                                          Tree tree(2, {{0, 1, -1}});
                                      });
    const std::vector<Edge> edges{{0, 1, 1}, {1, 2, 2}};
    Tree tree(3, edges);
    for (int i : {-1, 2})
    {
        must_throw<std::out_of_range>([&]
                                      {
                                          Tree bad(2, {{i, 1, 0}});
                                      });
        must_throw<std::out_of_range>([&]
                                      {
                                          Tree bad(2, {{0, i, 0}});
                                      });
        must_throw<std::out_of_range>([&]
                                      {
                                          static_cast<void>(tree.edge_weight(i));
                                      });
        must_throw<std::out_of_range>([&]
                                      {
                                          tree.set_edge_weight(i, 1);
                                      });
    }
    must_throw<std::invalid_argument>([&]
                                      {
                                          tree.set_edge_weight(0, -1);
                                      });
    check(tree, edges);
}
#endif
}

int main()
{
    check_random();
    check_ownership();
    check_equal_branches();
    check_deep_path();
#ifndef SKIP_RUNTIME_CHECKS
    check_failures();
#endif
}
