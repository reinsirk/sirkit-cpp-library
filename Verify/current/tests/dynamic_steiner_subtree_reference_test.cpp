// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Dynamic_Steiner_Subtree.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <queue>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Tree = sirkit::DynamicSteinerSubtree;
using Edges = std::vector<std::pair<int, int>>;
using Graph = std::vector<std::vector<int>>;

std::vector<bool> terminals_in_subtree(const Graph &graph, const std::vector<bool> &marked, int v, int root)
{
    std::vector<int> parent(graph.size(), -2);
    parent[root] = -1;
    std::vector<int> pending{root};
    for (std::size_t i = 0; i < pending.size(); ++i)
    {
        const int here = pending[i];
        for (const int next : graph[here])
        {
            if (next != parent[here])
            {
                parent[next] = here;
                pending.push_back(next);
            }
        }
    }
    std::vector<bool> terminals(graph.size());
    for (std::size_t i = 0; i < graph.size(); ++i)
    {
        if (marked[i])
        {
            for (int ancestor = static_cast<int>(i); ancestor != -1; ancestor = parent[ancestor])
            {
                if (ancestor == v)
                {
                    terminals[i] = true;
                    break;
                }
            }
        }
    }
    return terminals;
}

int prune_nonterminal_leaves(const Graph &graph, const std::vector<bool> &terminals)
{
    const int n = static_cast<int>(graph.size());
    std::vector<int> degree(n);
    std::queue<int> leaves;
    for (int v = 0; v < n; ++v)
    {
        degree[v] = static_cast<int>(graph[v].size());
        if (degree[v] <= 1 && !terminals[v])
        {
            leaves.push(v);
        }
    }
    int alive = n;
    while (!leaves.empty())
    {
        const int v = leaves.front();
        leaves.pop();
        if (degree[v] < 0)
        {
            continue;
        }
        degree[v] = -1;
        --alive;
        for (const int neighbor : graph[v])
        {
            if (degree[neighbor] > 0 && --degree[neighbor] <= 1 && !terminals[neighbor])
            {
                leaves.push(neighbor);
            }
        }
    }
    return alive;
}

void check_limits()
{
    const Tree empty(0, {});
    assert(empty.size() == 0 && empty.steiner_vertices() == 0);
    Tree singleton(1, {});
    assert(singleton.steiner_vertices() == 0);
    singleton.set_marked(0, false);
    assert(singleton.toggle(0));
    assert(singleton.steiner_vertices(0, 0) == 1);
    singleton.set_marked(0);
    assert(singleton.marked(0));
    assert(!singleton.toggle(0));
    assert(singleton.steiner_vertices(0, 0) == 0);

    const Edges edges{{0, 1}, {1, 2}, {1, 3}};
    Tree tree(4, edges, 3);
    tree.set_marked(0);
    tree.set_marked(2);
    Tree copy(tree);
    copy.set_marked(3);
    assert(tree.steiner_vertices() == 3);
    assert(copy.steiner_vertices() == 4);
    singleton = copy;
    assert(singleton.steiner_vertices() == 4);
    singleton = std::move(tree);
    assert(tree.steiner_vertices() == 0);
    assert(singleton.steiner_vertices() == 3);
    assert(singleton.steiner_vertices(2, 3) == 1);
    assert(singleton.steiner_vertices(2, 0) == 1);
    assert(singleton.steiner_vertices(1, 0) == 1);

#ifndef SKIP_RUNTIME_CHECKS
    bool caught = false;
    try
    {
        const std::array forest{std::pair{0, 1}};
        const Tree disconnected(3, forest);
    }
    catch (const std::invalid_argument &)
    {
        caught = true;
    }
    assert(caught);
    const auto expect_out_of_range = [](auto operation)
    {
        bool invalid = false;
        try
        {
            operation();
        }
        catch (const std::out_of_range &)
        {
            invalid = true;
        }
        assert(invalid);
    };
    expect_out_of_range([&]()
                        {
                            static_cast<void>(tree.marked(0));
                        });
    expect_out_of_range([&]()
                        {
                            static_cast<void>(singleton.marked(-1));
                        });
    expect_out_of_range([&]()
                        {
                            singleton.set_marked(4);
                        });
    expect_out_of_range([&]()
                        {
                            singleton.toggle(-1);
                        });
    assert(singleton.steiner_vertices() == 3);
#endif
}

void check_random()
{
    std::mt19937 rng(3442);
    for (int test = 0; test < 190; ++test)
    {
        const int n = 1 + static_cast<int>(rng() % 110);
        Edges edges;
        Graph graph(n);
        for (int v = 1; v < n; ++v)
        {
            const int parent = static_cast<int>(rng() % v);
            edges.emplace_back(parent, v);
            graph[parent].push_back(v);
            graph[v].push_back(parent);
        }
        Tree tree(n, edges, static_cast<int>(rng() % n));
        std::vector<bool> marked(n);
        for (int step = 0; step < 180; ++step)
        {
            const int v = static_cast<int>(rng() % n);
            if (step % 3 == 0)
            {
                marked[v] = !marked[v];
                assert(tree.toggle(v) == marked[v]);
            }
            else
            {
                marked[v] = step % 3 == 1;
                tree.set_marked(v, marked[v]);
            }
            assert(tree.marked(v) == marked[v]);
            assert(tree.steiner_vertices() == prune_nonterminal_leaves(graph, marked));
            const int w = static_cast<int>(rng() % n);
            const int root = static_cast<int>(rng() % n);
            const auto terminals = terminals_in_subtree(graph, marked, w, root);
            assert(tree.steiner_vertices(w, root) == prune_nonterminal_leaves(graph, terminals));
        }
    }
}

void check_rerooted_intervals(int n)
{
    // 1 の下に三つの枝を付ける。中央の枝を除くと先頭と末尾を結ぶ区間になる。
    Edges edges{{0, 1}, {1, 2}, {2, 3}, {1, 4}, {4, 5}, {1, 6}, {6, 7}};
    for (int v = 8; v < n; ++v)
    {
        edges.emplace_back(v - 1, v);
    }
    Tree tree(n, edges);
    tree.set_marked(5);
    assert(tree.steiner_vertices(1, 4) == 0);
    tree.set_marked(7);
    assert(tree.steiner_vertices(1, 5) == 1);
    tree.set_marked(3);
    assert(tree.steiner_vertices(1, 5) == 5);
    assert(tree.steiner_vertices(1, 0) == 7);
    tree.set_marked(0);
    assert(tree.steiner_vertices(1, 4) == 6);
    assert(!tree.toggle(5));
    assert(tree.steiner_vertices(1, 4) == 6);
    assert(tree.steiner_vertices(1, 7) == 4);
    assert(tree.steiner_vertices(1, 3) == 4);
    tree.set_marked(1);
    assert(tree.steiner_vertices() == 6);
    assert(!tree.toggle(1));
    assert(tree.steiner_vertices() == 6);
    assert(!tree.toggle(0));
    assert(!tree.toggle(7));
    assert(!tree.toggle(3));
    assert(tree.steiner_vertices(1, 5) == 0);

#ifndef SKIP_RUNTIME_CHECKS
    for (const auto &[v, root] : std::array{std::pair{-1, 0}, std::pair{0, n}, std::pair{n, n}})
    {
        bool caught = false;
        try
        {
            static_cast<void>(tree.steiner_vertices(v, root));
        }
        catch (const std::out_of_range &)
        {
            caught = true;
        }
        assert(caught);
    }
#endif
}

void check_word_boundaries()
{
    Tree saved(0, {});
    for (const int n : {31, 32, 33, 63, 64, 65, 96})
    {
        Edges edges;
        for (int i = 1; i < n; ++i)
        {
            edges.emplace_back(i - 1, i);
        }
        Tree tree(n, edges);
        tree.set_marked(n - 1);
        tree.set_marked(0);
        assert(tree.steiner_vertices() == n);
        assert(tree.steiner_vertices(1, 0) == 1);
        assert(tree.steiner_vertices(n - 2, n - 1) == 1);
        for (int i = n - 1; i >= 0; --i)
        {
            tree.set_marked(i);
            assert(tree.steiner_vertices() == n);
        }
        for (int v = 0; v < n; ++v)
        {
            for (int root = 0; root < n; ++root)
            {
                const int want = root == v ? n : (root < v ? n - v : v + 1);
                assert(tree.steiner_vertices(v, root) == want);
            }
        }
        saved = tree;
        assert(!tree.toggle(n - 1));
        assert(tree.steiner_vertices() == n - 1);
        assert(saved.marked(n - 1) && saved.steiner_vertices() == n);
        Tree moved(std::move(tree));
        assert(moved.size() == static_cast<std::size_t>(n));
        assert(tree.size() == 0 && tree.steiner_vertices() == 0);
        tree = std::move(moved);
        assert(moved.size() == 0 && moved.steiner_vertices() == 0);
        assert(tree.steiner_vertices() == n - 1);
    }
}

void check_mark_boundaries()
{
    constexpr int kSize = 262'145;
    constexpr std::array positions{0, 1, 62, 63, 64, 65, 4094, 4095, 4096, 4097,
                                   131071, 131072, 262142, 262143, 262144};
    Edges path;
    path.reserve(kSize - 1);
    for (int i = 1; i < kSize; ++i)
    {
        path.emplace_back(i - 1, i);
    }
    Tree tree(kSize, path);
    std::array<bool, positions.size()> active{};
    const auto compare = [&]()
    {
        for (int root : positions)
        {
            for (int v : positions)
            {
                int first = kSize, last = -1;
                for (std::size_t i = 0; i < positions.size(); ++i)
                {
                    const int x = positions[i];
                    if (active[i] && !(root < v && x < v) && !(root > v && x > v))
                    {
                        first = std::min(first, x);
                        last = std::max(last, x);
                    }
                }
                assert(tree.steiner_vertices(v, root) == (last < 0 ? 0 : last - first + 1));
            }
        }
    };
    for (std::size_t step = 0; step < 2 * positions.size(); ++step)
    {
        // 1 周目で全点を追加し、2 周目で空に戻す。
        const std::size_t i = (7 * step) % positions.size();
        active[i] = !active[i];
        assert(tree.toggle(positions[i]) == active[i]);
        compare();
    }
    assert(tree.steiner_vertices() == 0);
}

void check_long_path()
{
    constexpr int kSize = 200'000;
    Edges path;
    path.reserve(kSize - 1);
    for (int v = 1; v < kSize; ++v)
    {
        path.emplace_back(v - 1, v);
    }
    Tree tree(kSize, path);
    tree.set_marked(3);
    tree.set_marked(60000);
    tree.set_marked(kSize - 1);
    assert(tree.steiner_vertices() == kSize - 3);
    assert(tree.steiner_vertices(123, 0) == kSize - 60000);
    assert(tree.steiner_vertices(60000, kSize - 1) == 60000 - 3 + 1);
    tree.set_marked(3, false);
    assert(tree.steiner_vertices(60000, kSize - 1) == 1);
}
}

int main()
{
    check_limits();
    check_random();
    check_long_path();
    check_rerooted_intervals(8);
    check_rerooted_intervals(128);
    check_word_boundaries();
    check_mark_boundaries();
}
