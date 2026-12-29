// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Near_Tree_Distances.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <random>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
using Edge = std::pair<int, int>;

void check(int n, const std::vector<Edge> &edges)
{
    const sirkit::NearTreeDistances distances(n, edges);
    assert(distances.size() == n);
    constexpr int kDisconnected = 1000000;
    std::vector<std::vector<int>> expected(n, std::vector<int>(n, kDisconnected));
    for (const auto &[u, v] : edges)
    {
        expected[u][v] = expected[v][u] = 1;
    }
    for (int i = 0; i < n; ++i)
    {
        expected[i][i] = 0;
    }
    for (int via = 0; via < n; ++via)
    {
        for (int u = 0; u < n; ++u)
        {
            for (int v = 0; v < n; ++v)
            {
                expected[u][v] = std::min(expected[u][v], expected[u][via] + expected[via][v]);
            }
        }
    }
    for (int a = 0; a < n; ++a)
    {
        for (int b = 0; b < n; ++b)
        {
            assert(distances.distance(a, b) == (expected[a][b] == kDisconnected ? -1 : expected[a][b]));
        }
    }
}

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

void check_boundaries()
{
    check(0, {});
    check(1, {});
    check(1, {{0, 0}, {0, 0}});
    check(2, {{0, 1}, {1, 0}, {0, 1}});
    check(6, {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 0}});
    check(12, {{0, 9}, {9, 2}, {9, 7}, {5, 7}, {2, 3}, {4, 7}, {5, 4}, {2, 4}, {6, 11}, {6, 10}, {10, 11}, {6, 8}, {8, 11}, {6, 10}});
    must_throw<std::length_error>([]
                                  {
                                      static_cast<void>(sirkit::NearTreeDistances(-1, {}));
                                  });
#ifndef SKIP_RUNTIME_CHECKS
    for (const int invalid : {-1, 2})
    {
        const std::array first{Edge{invalid, 0}};
        const std::array second{Edge{0, invalid}};
        must_throw<std::out_of_range>([&]
                                      {
                                          static_cast<void>(sirkit::NearTreeDistances(2, first));
                                      });
        must_throw<std::out_of_range>([&]
                                      {
                                          static_cast<void>(sirkit::NearTreeDistances(2, second));
                                      });
        const sirkit::NearTreeDistances distance(2, {});
        must_throw<std::out_of_range>([&]
                                      {
                                          static_cast<void>(distance.distance(invalid, 0));
                                      });
        must_throw<std::out_of_range>([&]
                                      {
                                          static_cast<void>(distance.distance(0, invalid));
                                      });
    }
#endif
}

void check_bfs(int n, std::vector<Edge> edges)
{
    std::vector<std::vector<int>> graph(n);
    for (const auto &[u, v] : edges)
    {
        graph[u].push_back(v);
        graph[v].push_back(u);
    }
    const sirkit::NearTreeDistances original(n, edges);
    std::vector<Edge>().swap(edges);
    auto copy = original;
    const auto distances = std::move(copy);
    for (int root = 0; root < n; ++root)
    {
        std::vector<int> expected(n, -1);
        std::vector<int> queue{root};
        expected[root] = 0;
        for (std::size_t i = 0; i < queue.size(); ++i)
        {
            const int u = queue[i];
            for (const int v : graph[u])
            {
                if (expected[v] < 0)
                {
                    expected[v] = expected[u] + 1;
                    queue.push_back(v);
                }
            }
        }
        for (int v = 0; v < n; ++v)
        {
            assert(original.distance(root, v) == expected[v]);
            assert(distances.distance(v, root) == expected[v]);
        }
    }
}

void check_core()
{
    check_bfs(12, {{1, 2}, {2, 3}, {3, 1}, {1, 4}, {4, 5}, {1, 6}, {7, 8}, {8, 9}, {7, 10}});
    // A cycle attached at one junction, two parallel chains, and different components.
    check(17, {{0, 1}, {1, 2}, {2, 0}, {1, 3}, {1, 4}, {4, 5}, {5, 6}, {6, 3}, {1, 7}, {7, 8}, {8, 3}, {2, 9}, {7, 10}, {10, 11}, {12, 13}, {13, 14}, {14, 12}, {15, 16}});
    // Two disconnected cores, each with exactly the requested number of junctions.
    std::mt19937 rng(8434);
    for (const int count : {31, 32, 33, 34, 63, 64, 65, 66, 90})
    {
        std::vector<Edge> edges;
        for (const int base : {0, count + 7})
        {
            for (int i = 0; i < count; ++i)
            {
                edges.emplace_back(base + i, base + (i + 1) % count);
                edges.emplace_back(base + i, base + (i + 2) % count);
            }
            edges.emplace_back(base, base + count);
            for (int i = 1; i < 7; ++i)
            {
                edges.emplace_back(base + count + i, base + count + (i - 1) / 2);
            }
        }
        std::shuffle(edges.begin(), edges.end(), rng);
        check_bfs(2 * (count + 7), edges);
    }

    // Each low-index endpoint has one private edge and one to a common hub.
    // Choosing that hub first needs an extra BFS.
    std::vector<Edge> fan;
    for (int i = 1; i < 68; ++i)
    {
        fan.emplace_back(0, i);
    }
    for (int i = 1; i <= 33; ++i)
    {
        fan.emplace_back(i, 34);
        fan.emplace_back(i, 34 + i);
    }
    check_bfs(68, fan);
    // Start in an attached tree. The smallest vertex in the core is not the entry.
    std::vector<Edge> tree{{0, 2}};
    for (int i = 3; i <= 128; ++i)
    {
        tree.emplace_back((i + 1) / 2, i);
    }
    for (int i = 65; i <= 128; ++i)
    {
        tree.emplace_back(i, 1);
    }
    check_bfs(129, tree);

    // 33 junctions remain. Replacing the edge between 0 and 32 by a long chain
    // puts the square table just above, at and below the number of core vertices.
    for (const int n : {1088, 1089, 1090})
    {
        std::vector<Edge> edges;
        for (int i = 0; i < n; ++i)
        {
            edges.emplace_back(i, (i + 1) % n);
        }
        for (int i = 0; i < 33; ++i)
        {
            edges.emplace_back(i, (i + 2) % 33);
        }
        check_bfs(n, std::move(edges));
    }
    for (int t = 0; t < 40; ++t)
    {
        const int n = 85 + rng() % 100;
        std::vector<Edge> edges;
        for (int v = 1; v < n; ++v)
        {
            edges.emplace_back(v, rng() % v);
        }
        for (int i = 0; i < n + t * 3; ++i)
        {
            edges.emplace_back(rng() % n, rng() % n);
        }
        check_bfs(n, std::move(edges));
    }
}

void check_hub_layers()
{
    // Just below, at and above c*ceil(c/64) edges in the core.
    for (const int count : {65, 127, 128, 129, 255, 256, 257})
    {
        std::vector<Edge> edges;
        const int width = (count + 63) / 64;
        for (int k = 1; k <= width; ++k)
        {
            for (int i = 0; i < count; ++i)
            {
                edges.emplace_back(i, (i + k) % count);
            }
        }
        check_bfs(count, edges);
        edges.pop_back();
        check_bfs(count, edges);
        edges.emplace_back(count - 1, width - 1);
        edges.emplace_back(0, width + 1);
        check_bfs(count, edges);
    }
    // Almost all vertices are adjacent; the remaining vertex is reached last.
    for (const int count : {63, 64, 65, 97, 128, 129})
    {
        std::vector<Edge> edges;
        for (int i = 0; i < count; ++i)
        {
            for (int j = 0; j < i; ++j)
            {
                edges.emplace_back(j, i);
            }
        }
        check_bfs(count, edges);
        edges.emplace_back(1, count);
        edges.emplace_back(count, count + 1);
        edges.emplace_back(count + 1, 2);
        edges.emplace_back(1, count);
        edges.emplace_back(count + 1, count + 1);
        check_bfs(count + 2, std::move(edges));
    }
}

void check_tables()
{
    using sirkit::detail::near_tree_table_size;
    const auto maximum = std::vector<int>().max_size();
    assert(near_tree_table_size(0, maximum) == 0);
    assert(near_tree_table_size(2, maximum / 2) == 2 * (maximum / 2));
    must_throw<std::length_error>([&]
                                  {
                                      static_cast<void>(near_tree_table_size(2, maximum / 2 + 1));
                                  });
    // Degree 3 and degree 9 give a different matrix budget. Exercise
    // both sides of the switch, including the exact boundary.
    for (int degree : {3, 9})
    {
        const int r = degree == 3 ? 48 : 40;
        const int groups = r / (degree - 1);
        const int boundary = r * r * degree / 96;
        std::vector<Edge> all;
        int start = 0;
        for (int delta : {-1, 0, 1})
        {
            const int n = boundary + delta;
            for (int i = 0; i < n; ++i)
            {
                all.emplace_back(start + i, start + (i + 1) % n);
            }
            for (int i = groups; i < r; ++i)
            {
                all.emplace_back(start + i, start + i % groups);
            }
            start += n;
        }
        // Add separate singleton, path and cycle components to exercise
        // labels for roots with and without attached vertices.
        all.emplace_back(start, start + 1);
        all.emplace_back(start + 2, start + 3);
        all.emplace_back(start + 3, start + 4);
        all.emplace_back(start + 4, start + 2);
        check_bfs(start + 6, std::move(all));
    }
}

void check_trees()
{
    // All increasing rooted trees of size 8, including paths and stars.
    std::vector<Edge> edges;
    for (int t = 0; t < 5040; ++t)
    {
        int rank = t;
        edges.clear();
        for (int v = 1; v < 8; ++v)
        {
            edges.emplace_back(v, rank % v);
            rank /= v;
        }
        check(8, edges);
    }
    // Label intervals cross powers of two at different positions in a forest.
    std::mt19937 rng(91643);
    for (const int n : {255, 256, 257, 511, 512, 513})
    {
        edges.clear();
        std::vector<int> labels(n);
        for (int i = 0; i < n; ++i)
        {
            labels[i] = i;
        }
        std::shuffle(labels.begin(), labels.end(), rng);
        for (int i = 1; i < n; ++i)
        {
            edges.emplace_back(labels[i], labels[(i - 1) / 2]);
        }
        check_bfs(n, edges);
        for (int t = 0; t < 5; ++t)
        {
            for (int i = 1; i < n; ++i)
            {
                edges[i - 1].second = labels[rng() % (i + 1)];
            }
            check_bfs(n, edges);
        }
    }
}

void check_large()
{
    constexpr int n = 100000;
    std::vector<Edge> edges;
    for (int i = 1; i < n; ++i)
    {
        edges.emplace_back(i - 1, i);
        edges.emplace_back(i, i - 1);
        edges.emplace_back(i, i);
    }
    const sirkit::NearTreeDistances line(n, edges);
    edges.emplace_back(0, n - 1);
    const sirkit::NearTreeDistances ring(n, edges);
    edges.clear();
    for (int i = 1; i < n; ++i)
    {
        edges.emplace_back(n - 1, i - 1);
    }
    const sirkit::NearTreeDistances star(n, edges);
    std::mt19937 rng(12519);
    for (int i = 0; i < n; ++i)
    {
        const int j = rng() % n;
        const int diff = std::abs(i - j);
        assert(line.distance(i, j) == diff);
        assert(ring.distance(j, i) == std::min(diff, n - diff));
        const int via_center = (i != n - 1) + (j != n - 1);
        assert(star.distance(i, j) == (i == j ? 0 : via_center));
    }
    assert(line.distance(0, n - 1) == n - 1);
    assert(ring.distance(0, n - 1) == 1);
}

void check_random()
{
    std::mt19937 rng(110);
    for (int t = 0; t < 800; ++t)
    {
        const int n = 1 + static_cast<int>(rng() % 17);
        const unsigned m = rng() % (5 * n + 1);
        std::vector<Edge> edges;
        for (unsigned i = 0; i < m; ++i)
        {
            edges.emplace_back(rng() % n, rng() % n);
        }
        check(n, edges);
    }
}
} // namespace

int main(int argc, char **argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "invalid")
    {
        static_cast<void>(sirkit::NearTreeDistances(-1, {}));
        return 1;
    }
    check_boundaries();
    check_core();
    check_hub_layers();
    check_tables();
    check_trees();
    check_large();
    check_random();
}
