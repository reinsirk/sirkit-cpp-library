// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Near_Tree_Simple_Paths.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Edge = std::pair<int, int>;
using Path = std::vector<std::size_t>;
using Segments = std::span<const sirkit::NearTreePathSegment>;
using sirkit::for_each_near_tree_simple_path;
using sirkit::near_tree_simple_path_counts;

template <class Error, class Function>
void must_throw(Function fn)
{
    try
    {
        fn();
        assert(false);
    }
    catch (const Error &)
    {
    }
}

// 縮約せず、次に使える辺を入力中から毎回全探索する。
std::vector<Path> reference(int n, const std::vector<Edge> &edges, int source, int target)
{
    std::vector<Path> paths;
    Path path;
    std::vector<bool> seen(n);
    auto search = [&](auto &self, int u) -> void
    {
        if (u == target)
        {
            paths.push_back(path);
            return;
        }
        seen[u] = true;
        for (std::size_t id = 0; id < edges.size(); ++id)
        {
            const auto [a, b] = edges[id];
            if (a != u && b != u)
            {
                continue;
            }
            const int v = a == u ? b : a;
            if (!seen[v])
            {
                path.push_back(id);
                self(self, v);
                path.pop_back();
            }
        }
        seen[u] = false;
    };
    search(search, source);
    return paths;
}

void compare(int n, const std::vector<Edge> &edges, int source, int target)
{
    const auto saved = edges;
    auto expected = reference(n, edges, source, target);
    std::vector<std::uint64_t> counts(n);
    for (const auto &path : expected)
    {
        ++counts[path.size()];
    }
    assert(near_tree_simple_path_counts(n, edges, source, target) == counts);
    std::vector<Path> paths;
    bool complete = true;
    const auto verify = [&](int length, Segments segments)
    {
        assert(0 <= length && length < n);
        assert(segments.empty() == (source == target));
        auto &path = paths.emplace_back();
        std::vector<bool> seen(n);
        int u = source;
        seen[u] = true;
        for (const auto &part : segments)
        {
            assert(part.from == u && !part.edge_ids.empty());
            for (std::size_t id : part.edge_ids)
            {
                assert(id < edges.size());
                const auto [a, b] = edges[id];
                assert(u == a || u == b);
                u = u == a ? b : a;
                assert(!seen[u]);
                seen[u] = true;
                path.push_back(id);
            }
            assert(u == part.to);
        }
        assert(u == target && std::cmp_equal(path.size(), length));
        return complete;
    };
    for_each_near_tree_simple_path(n, edges, source, target, verify);
    assert(edges == saved);
    std::sort(expected.begin(), expected.end());
    std::sort(paths.begin(), paths.end());
    assert(paths == expected);
    if (!expected.empty())
    {
        complete = false;
        paths.clear();
        for_each_near_tree_simple_path(n, edges, source, target, verify);
        assert(paths.size() == 1 && std::binary_search(expected.begin(), expected.end(), paths.front()));
    }
}

void exhaustive()
{
    // 5頂点までの単純グラフ、3頂点の自己ループを含む多重度2までのグラフ。
    for (int n = 1; n <= 5; ++n)
    {
        for (int mask = 0; mask < (1 << (n * (n - 1) / 2)); ++mask)
        {
            std::vector<Edge> edges;
            for (int v = 1; v < n; ++v)
            {
                for (int u = 0; u < v; ++u)
                {
                    if (mask >> (v * (v - 1) / 2 + u) & 1)
                    {
                        edges.emplace_back(u, v);
                    }
                }
            }
            for (int s = 0; s < n; ++s)
            {
                for (int t = 0; t < n; ++t)
                {
                    compare(n, edges, s, t);
                }
            }
        }
    }
    for (int mask = 0; mask < 729; ++mask)
    {
        std::vector<Edge> edges;
        int digits = mask;
        for (int v = 0; v < 3; ++v)
        {
            for (int u = 0; u <= v; ++u)
            {
                for (int j = 0; j < digits % 3; ++j)
                {
                    edges.emplace_back(u, v);
                }
                digits /= 3;
            }
        }
        for (int i = 0; i < 9; ++i)
        {
            compare(3, edges, i / 3, i % 3);
        }
    }
}

void random_graphs()
{
    std::mt19937 generator(419);
    for (int trial = 0; trial < 5000; ++trial)
    {
        const int n = 2 + generator() % 9;
        std::vector<Edge> edges;
        if (trial % 2 == 0)
        {
            for (int v = 1; v < n; ++v)
            {
                edges.emplace_back(v, generator() % v);
            }
        }
        const int m = generator() % (n + 9);
        while (std::cmp_less(edges.size(), m))
        {
            const int u = generator() % n;
            const int v = generator() % n;
            edges.emplace_back(u, v);
        }
        std::shuffle(edges.begin(), edges.end(), generator);
        const int s = generator() % n;
        const int t = generator() % n;
        compare(n, edges, s, t);
        compare(n, edges, t, s);
    }
}

void check_compression()
{
    constexpr int n = 200000;
    std::vector<Edge> edges;
    for (int v = 1; v < n; ++v)
    {
        edges.emplace_back(v, v - 1);
    }
    std::vector<std::uint64_t> expected(n);
    expected.back() = 1;
    assert(near_tree_simple_path_counts(n, edges, n - 1, 0) == expected);
    for (int start : {0, n - 1})
    {
        int calls = 0;
        for_each_near_tree_simple_path(n, edges, start, n - 1 - start, [&](int length, Segments path)
                                       {
                                           ++calls;
                                           assert(length == n - 1 && path.size() == 1);
                                           const auto [from, to, ids] = path.front();
                                           assert(from == start && to == n - 1 - start && ids.size() == n - 1);
                                           for (int i = 0; i < length; ++i)
                                           {
                                               assert(std::cmp_equal(ids[i], start == 0 ? i : n - 2 - i));
                                           }
                                       });
        assert(calls == 1);
    }

    // 経路上の頂点ごとに三角形があり、縮約後にも長い鎖が残る。
    constexpr int size = 50000;
    edges.clear();
    for (int v = 1; v <= size; ++v)
    {
        const int a = size + 2 * v - 1;
        edges.emplace_back(v - 1, v);
        edges.emplace_back(v, a);
        edges.emplace_back(a, a + 1);
        edges.emplace_back(a + 1, v);
    }
    expected.assign(3 * size + 1, 0);
    expected[size] = 1;
    assert(near_tree_simple_path_counts(3 * size + 1, edges, 0, size) == expected);
    int calls = 0;
    for_each_near_tree_simple_path(3 * size + 1, edges, size, 0, [&](int length, Segments path)
                                   {
                                       ++calls;
                                       assert(length == size);
                                       int current = size;
                                       for (const auto &part : path)
                                       {
                                           for (std::size_t id : part.edge_ids)
                                           {
                                               --current;
                                               assert(std::cmp_equal(id, current * 4));
                                           }
                                       }
                                       assert(current == 0);
                                   });
    assert(calls == 1);

    // 始点側に大量のパスがあっても別成分なら列挙を始めない。
    edges.clear();
    for (int i = 1; i < 32; ++i)
    {
        for (int j = 0; j < i; ++j)
        {
            edges.emplace_back(i, j);
        }
    }
    assert(near_tree_simple_path_counts(33, edges, 0, 32) == std::vector<std::uint64_t>(33));
    for_each_near_tree_simple_path(33, edges, 0, 32, [](int, Segments)
                                   {
                                       assert(false);
                                   });
}

void check_boundaries()
{
    // 終点で折り返す2本の辺を除くと、辺番号のXORが非零でも接続先は残らない。
    compare(3, {{1, 2}, {2, 1}}, 0, 1);
    compare(5, {{0, 3}, {1, 2}, {2, 1}, {3, 4}, {0, 4}}, 0, 1);
    for (int length : {62, 63, 64, 65})
    {
        // 多重辺の本数と、縮約後の頂点数が64の前後に来る場合を別々に調べる。
        compare(2, std::vector<Edge>(length, {0, 1}), 0, 1);
        std::vector<Edge> direct(length - 3, {0, 2});
        direct.insert(direct.end(), {{0, 1}, {1, 2}, {1, 2}});
        compare(3, direct, 0, 2);
        compare(3, direct, 2, 0);
        std::vector<Edge> edges;
        for (int v = 1; v <= length; ++v)
        {
            const int a = length + 2 * v - 1;
            edges.emplace_back(v, v - 1);
            edges.emplace_back(v, a);
            edges.emplace_back(a, a + 1);
            edges.emplace_back(a + 1, v);
        }
        compare(3 * length + 1, edges, 0, length);
        edges.emplace_back(0, length);
        compare(3 * length + 1, edges, length, 0);
    }
}

void check_many_paths()
{
    // 連続する三角形ごとに直進か迂回を選ぶ。全2^21通りを長さ別に集計する。
    constexpr int k = 21;
    std::vector<Edge> edges;
    std::vector<std::uint64_t> expected(2 * k + 1);
    expected[k] = 1;
    for (int i = 1; i <= k; ++i)
    {
        edges.emplace_back(i - 1, i);
        edges.emplace_back(i - 1, k + i);
        edges.emplace_back(i, k + i);
        expected[k + i] = expected[k + i - 1] * (k - i + 1) / i;
    }
    assert(near_tree_simple_path_counts(2 * k + 1, edges, 0, k) == expected);
}

void check_serial_paths()
{
    // 2通りの長さの差を変え、後半の更新で密な場合と疎な場合を両方通る。
    for (int gap : {2, 3, 4, 5, 32})
    {
        std::vector<Edge> choices{{0, 1}, {0, 3}, {1, 2}, {1, 4}, {4, 2}};
        int u = 3;
        for (int i = 1; i < gap; ++i)
        {
            choices.emplace_back(u, i + 4);
            u = i + 4;
        }
        choices.emplace_back(u, 1);
        compare(gap + 4, choices, 0, 2);
        compare(gap + 4, choices, 2, 0);
    }

    // 頂点を1個増やしても、道筋が1通りなら平行辺の全組合せを列挙せずに数えられる。
    for (int k : {63, 64})
    {
        std::vector<Edge> edges;
        for (int i = 0; i < k; ++i)
        {
            edges.insert(edges.end(), 2, {i, i + 1});
        }
        assert(sirkit::detail::NearTreePathGraph(k + 1, edges, 0, k, false).serial);
        if (k == 63)
        {
            assert(near_tree_simple_path_counts(k + 1, edges, 0, k).back() == (std::uint64_t{1} << 63));
            edges.emplace_back(0, 1);
            assert(near_tree_simple_path_counts(k + 1, edges, 0, k).back() == (std::uint64_t{3} << 62));
            edges.emplace_back(1, 2);
        }
        must_throw<std::overflow_error>([&]
                                        {
                                            (void)near_tree_simple_path_counts(k + 1, edges, 0, k);
                                        });
        bool visited = false;
        for_each_near_tree_simple_path(k + 1, edges, 0, k, [&](int length, Segments)
                                       {
                                           assert(!visited && length == k);
                                           visited = true;
                                           return false;
                                       });
        assert(visited);
    }

    // 始点から進めない先にある分岐は、通る頂点の順序に影響しない。
    std::vector<Edge> chain;
    for (int i = 0; i < 30; ++i)
    {
        chain.insert(chain.end(), 2, {i, i + 1});
    }
    chain.insert(chain.end(), {{0, 31}, {0, 32}, {31, 32}, {31, 32}});
    assert(sirkit::detail::NearTreePathGraph(33, chain, 0, 30, false).serial);
    assert(near_tree_simple_path_counts(33, chain, 0, 30)[30] == (std::uint64_t{1} << 30));

    // 始点の外に平行辺と橋の列があっても、終点へ直行する経路だけが残る。
    std::vector<Edge> branch{{0, 1}, {0, 2}};
    for (int v = 2; v < 66; v += 2)
    {
        branch.insert(branch.end(), 2, {v, v + 1});
        if (v + 2 < 66)
        {
            branch.emplace_back(v + 1, v + 2);
        }
    }
    assert(sirkit::detail::NearTreePathGraph(66, branch, 0, 1, false).serial);
    int calls = 0;
    const auto only_path = [&](int length, Segments path)
    {
        ++calls;
        assert(length == 1 && path.size() == 1 && path.front().edge_ids.front() == 0);
    };
    for_each_near_tree_simple_path(66, branch, 0, 1, only_path);
    assert(calls == 1);
}

void check_contracts()
{
    const std::array edges{Edge{0, 1}, Edge{1, 2}, Edge{2, 0}};
    must_throw<std::runtime_error>([&]
                                   {
                                       for_each_near_tree_simple_path(3, edges, 0, 1, [state = std::make_unique<int>(0)](int, Segments)
                                                                      {
                                                                          if (++*state == 2)
                                                                          {
                                                                              throw std::runtime_error("stop");
                                                                          }
                                                                      });
                                   });
    const auto nested = [&](int, Segments path)
    {
        const std::size_t first = path.front().edge_ids.front();
        assert((near_tree_simple_path_counts(3, edges, 0, 1) == std::vector<std::uint64_t>{0, 1, 1}));
        assert(first == path.front().edge_ids.front());
    };
    for_each_near_tree_simple_path(3, edges, 0, 1, nested);

    int count_until_stop = 0;
    for_each_near_tree_simple_path(3, edges, 0, 1, [&](int, Segments)
                                   {
                                       ++count_until_stop;
                                       return false;
                                   });
    assert(count_until_stop == 1);
    for_each_near_tree_simple_path(3, edges, 0, 1, [&](int, Segments)
                                   {
                                       ++count_until_stop;
                                       return true;
                                   });
    assert(count_until_stop == 3);
    for_each_near_tree_simple_path(3, edges, 2, 2, [&](int distance, Segments parts)
                                   {
                                       ++count_until_stop;
                                       assert(distance == 0 && parts.empty());
                                       return false;
                                   });
    assert(count_until_stop == 4);

    // 各段に3本の平行辺。3^40はuint64_tに収まり、3^41は収まらない。
    std::vector<Edge> parallel;
    std::uint64_t ways = 1;
    for (int v = 1; v <= 40; ++v)
    {
        parallel.insert(parallel.end(), 3, {v - 1, v});
        ways *= 3;
    }
    assert(near_tree_simple_path_counts(41, parallel, 0, 40).back() == ways);
    parallel.insert(parallel.end(), 3, {40, 41});
    must_throw<std::overflow_error>([&]
                                    {
                                        (void)near_tree_simple_path_counts(42, parallel, 0, 41);
                                    });
#ifndef SKIP_RUNTIME_CHECKS
    for (const auto [n, s, t] : {std::array{-1, 0, 0}, std::array{0, 0, 0}, std::array{2, -1, 0},
                                 std::array{2, 2, 0}, std::array{2, 0, -1}, std::array{2, 0, 2}})
    {
        must_throw<std::out_of_range>([&]
                                      {
                                          (void)near_tree_simple_path_counts(n, {}, s, t);
                                      });
        must_throw<std::out_of_range>([&]
                                      {
                                          for_each_near_tree_simple_path(n, {}, s, t, nested);
                                      });
    }
    const std::array invalid_loop_query{Edge{0, 5}};
    must_throw<std::out_of_range>([&]
                                  {
                                      (void)near_tree_simple_path_counts(2, invalid_loop_query, 0, 0);
                                  });
    must_throw<std::out_of_range>([&]
                                  {
                                      for_each_near_tree_simple_path(2, invalid_loop_query, 0, 0, [](int, Segments)
                                                                     {
                                                                         assert(false);
                                                                     });
                                  });
    for (const auto &bad : {Edge{-1, 0}, Edge{2, 0}, Edge{0, -1}, Edge{0, 2}, Edge{2, 2}})
    {
        const std::array invalid{Edge{0, 1}, bad};
        must_throw<std::out_of_range>([&]
                                      {
                                          (void)near_tree_simple_path_counts(2, invalid, 0, 1);
                                      });
        must_throw<std::out_of_range>([&]
                                      {
                                          for_each_near_tree_simple_path(2, invalid, 0, 1, nested);
                                      });
    }
#endif
}
} // namespace

int main()
{
    exhaustive();
    random_graphs();
    check_compression();
    check_boundaries();
    check_many_paths();
    check_serial_paths();
    check_contracts();
}
