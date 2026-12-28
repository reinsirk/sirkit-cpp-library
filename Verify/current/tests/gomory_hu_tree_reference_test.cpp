// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_GOMORY_HU_TREE_DEFINED
#include "../../../Graph/Gomory_Hu_Tree.cpp"
#endif
#ifndef SIRKIT_BOTTLENECK_PAIR_HISTOGRAM_DEFINED
#include "../../../Graph/Bottleneck_Pair_Histogram.cpp"
#endif
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Tree = sirkit::GomoryHuTree;
using Edges = std::vector<sirkit::GomoryHuEdge>;
using Matrix = std::vector<std::vector<std::uint64_t>>;
constexpr auto kOverflow = std::uint64_t{1} << 63;
constexpr auto kMax = std::numeric_limits<std::int64_t>::max();

template <class Side>
std::uint64_t capacity(const Edges &edges, Side side)
{
    std::uint64_t result = 0;
    for (const auto &[u, v, weight] : edges)
    {
        if (side(u) != side(v))
        {
            result = std::min(kOverflow, result + static_cast<std::uint64_t>(weight));
        }
    }
    return result;
}

// 各分割とその補集合は同じカット。頂点0を含まない側を全列挙する。
Matrix enumerate(int n, const Edges &edges)
{
    Matrix best(n, std::vector<std::uint64_t>(n, kOverflow));
    for (unsigned mask = 2; mask < (1U << n); mask += 2)
    {
        const auto side = [mask](int v)
        {
            return (mask >> v) & 1U;
        };
        const auto value = capacity(edges, side);
        for (int u = 0; u < n; ++u)
        {
            for (int v = u + 1; v < n; ++v)
            {
                if (side(u) != side(v))
                {
                    best[u][v] = std::min(best[u][v], value);
                }
            }
        }
    }
    return best;
}

// 元の辺順と頂点番号で、各頂点対に対してグラフを作り直す。
Matrix flows(int n, const Edges &edges)
{
    Matrix best(n, std::vector<std::uint64_t>(n));
    for (int u = 0; u < n; ++u)
    {
        for (int v = u + 1; v < n; ++v)
        {
            sirkit::MaxFlowGraph<std::uint64_t> graph(n);
            for (const auto &[a, b, w] : edges)
            {
                graph.add_edge(a, b, w);
                graph.add_edge(b, a, w);
            }
            best[u][v] = graph.flow(u, v);
        }
    }
    return best;
}

void check(int n, const Edges &edges, const Matrix &best)
{
    const Tree tree(n, edges);
    assert(tree.size() == n);
    const auto links = tree.edges();
    const int m = std::max(0, n - 1);
    assert(static_cast<int>(links.size()) == m);
    std::vector<std::vector<bool>> sides(m, std::vector<bool>(n));
    std::vector<sirkit::BottleneckEdge> histogram_edges;
    for (int i = 0; i < m; ++i)
    {
        const auto [a, b, w] = links[i];
        assert(a == i + 1 && b >= 0 && b < n && b != a);
        histogram_edges.push_back({a, b, w});
        auto &side = sides[i];
        for (const int v : tree.cut_side(i))
        {
            assert(v >= 0 && v < n && !side[v]);
            side[v] = true;
        }
        assert(side[a] && !side[b] && !side[0]);
        // 木ではこの辺だけが分割をまたぎ、元のグラフでは辺容量の和が重みに一致する。
        for (int j = 0; j < m; ++j)
        {
            const auto [u, v, weight] = links[j];
            assert((side[u] != side[v]) == (i == j));
        }
        assert(capacity(edges, [&](int v)
                        {
                            return side[v];
                        }) == static_cast<std::uint64_t>(w));
    }

    std::map<std::int64_t, std::uint64_t> histogram;
    for (int u = 0; u < n; ++u)
    {
        assert(!tree.min_cut(u, u));
        for (int v = u + 1; v < n; ++v)
        {
            const auto result = tree.min_cut(u, v).value();
            const auto reverse = tree.min_cut(v, u).value();
            assert(result.value >= 0 && static_cast<std::uint64_t>(result.value) == best[u][v]);
            assert(reverse.value == result.value && reverse.edge_id == result.edge_id);
            int first = 0;
            while (first < m && (sides[first][u] == sides[first][v] || links[first].weight != result.value))
            {
                ++first;
            }
            assert(first < m && result.edge_id == first);
            ++histogram[result.value];
        }
    }
    const auto buckets = sirkit::bottleneck_pair_histogram(n, histogram_edges);
    assert(buckets.size() == histogram.size());
    std::size_t i = 0;
    for (const auto &[weight, count] : histogram)
    {
        assert(buckets[i].weight == weight && buckets[i].maximin_pairs == count);
        ++i;
    }
}

void small(int n, const Edges &edges)
{
    check(n, edges, enumerate(n, edges));
}

template <class Exception, class F>
void expect(F test)
{
    try
    {
        test();
    }
    catch (const Exception &)
    {
        return;
    }
    assert(false);
}

void boundaries()
{
    small(0, {});
    small(1, {{0, 0, kMax}});
    small(5, {{1, 1, 7}, {1, 2, 0}});
    small(6, {{1, 3, 7}, {3, 1, 2}, {2, 3, 4}, {4, 5, 7}, {5, 0, 0}});
    small(3, {{0, 1, 1}, {0, 2, 2}, {1, 2, 3}});
    small(3, {{0, 1, 1}, {0, 2, 3}, {1, 2, 2}});
    small(4, {{1, 0, kMax}, {1, 2, kMax}, {1, 3, kMax}});
    small(4, {{0, 1, kMax - 1}, {1, 0}, {1, 2, kMax}, {2, 3, kMax}, {3, 3, kMax}});
    small(3, {{0, 1, kMax - 1}, {1, 2, kMax - 1}, {0, 2}});
    small(3, {{0, 1, kMax - 1}, {1, 2, kMax - 2}, {1, 2}, {0, 2}});
    expect<std::overflow_error>([]
                                {
                                    Tree tree(2, Edges{{0, 1, kMax}, {0, 1}, {1, 0}});
                                });
    expect<std::length_error>([]
                              {
                                  Tree tree(-1, {});
                              });
    expect<std::overflow_error>([]
                                {
                                    Tree tree(2, Edges{{0, 1, kMax}, {0, 1}});
                                });
    expect<std::overflow_error>([]
                                {
                                    Tree tree(3, Edges{{0, 1}, {0, 2}, {1, 2, kMax}});
                                });
#ifndef SKIP_RUNTIME_CHECKS
    expect<std::out_of_range>([]
                              {
                                  Tree tree(0, Edges{{0, 0}});
                              });
    expect<std::invalid_argument>([]
                                  {
                                      Tree tree(1, Edges{{0, 0, -1}});
                                  });
    const Tree tree(2, {});
    for (const int v : {-1, 2})
    {
        expect<std::out_of_range>([&]
                                  {
                                      Tree invalid(2, Edges{{0, v, 0}});
                                  });
        expect<std::out_of_range>([&]
                                  {
                                      tree.min_cut(v, v);
                                  });
        expect<std::out_of_range>([&]
                                  {
                                      tree.min_cut(0, v);
                                  });
        expect<std::out_of_range>([&]
                                  {
                                      tree.cut_side(v);
                                  });
    }
#endif
}

void ownership()
{
    Edges edges{{0, 1, 7}, {0, 2, 8}, {1, 2, 3}};
    const Tree original(3, edges);
    edges.clear();
    auto copy = original;
    assert(copy.edges().data() != original.edges().data());
    assert(copy.min_cut(0, 1)->value == 10);
    auto moved = std::move(copy);
    assert(copy.size() == 0 && copy.edges().empty());
    copy = moved;
    moved = Tree(0, {});
    assert(copy.min_cut(0, 2)->value == 11);
    assert(original.min_cut(1, 2)->value == 10);
}

void residual_capacities()
{
    // 閉路に接続した橋を限界まで流すと、反対向きの残余容量は2 * INT64_MAXになる。
    small(6, {{1, 0, kMax}, {1, 2, 2}, {2, 3, 7}, {3, 1, 9}, {1, 4, kMax}, {4, 5, kMax}});
    small(4, {{1, 0, kMax - 2}, {0, 2}, {2, 1}, {3, 0}, {1, 3}});

    // 向きと辺の順番を変え、初期値からの増分だけで同じカットが得られるか確かめる。
    std::mt19937 random(3507);
    constexpr std::int64_t values[]{1, 2, 17, kMax / 3, kMax / 2, kMax - 1, kMax};
    for (int trial = 0; trial < 180; ++trial)
    {
        const int n = 3 + trial % 6;
        Edges edges;
        for (int v = 0; v < n + 2; ++v)
        {
            const int a = v % n;
            const int b = (a + (v < n ? 1 : 2)) % n;
            edges.push_back({a, b, values[random() % 7]});
        }
        const auto best = enumerate(n, edges);
        std::shuffle(edges.begin(), edges.end(), random);
        for (auto &edge : edges)
        {
            if (random() & 1U)
            {
                std::swap(edge.from, edge.to);
            }
        }
        bool overflow = false;
        for (int i = 0; i < n; ++i)
        {
            for (int j = i + 1; j < n; ++j)
            {
                overflow |= best[i][j] == kOverflow;
            }
        }
        if (overflow)
        {
            expect<std::overflow_error>([&]
                                        {
                                            Tree tree(n, edges);
                                        });
        }
        else
        {
            check(n, edges, best);
        }
    }
}

void bridges()
{
    for (const int n : {31, 32, 33, 50})
    {
        // 頂点番号の大小と親子関係を逆にする。各成分の入口は最小番号とは限らない。
        Edges edges;
        for (int i = 0; i + 1 < n; ++i)
        {
            edges.push_back({(n - i) % n, n - i - 1, i + 1});
        }
        edges.push_back({n - 1, n - 3, 13});
        edges.push_back({5, 4, 7});
        edges.push_back({7, 11, 2});
        edges.push_back({6, 20, 0});
        check(n, edges, flows(n, edges));
        edges.push_back({0, 1, 7});
        check(n, edges, flows(n, edges));
    }
}

void unit_connectivity()
{
    // 容量1なら、異なる2頂点の最小カットが2以上であることと同じ2辺連結成分に属することは同値。
    constexpr int kN = 68;
    Edges edges;
    for (int i = 0; i < 64; i += 4)
    {
        edges.push_back({i, i + 1});
        edges.push_back({i + 1, i + 2});
        edges.push_back({i + 2, i + 3});
        edges.push_back({i + 3, i});
        edges.push_back({i, i + 2});
        edges.push_back({i + 2, i + 4});
    }
    const Tree tree(kN, edges);
    sirkit::UndirectedLowLink low(kN);
    for (const auto &[u, v, weight] : edges)
    {
        low.add_edge(u, v);
    }
    low.build();
    std::vector<int> block(kN);
    for (const auto &group : low.two_edge_components())
    {
        for (const int v : group)
        {
            block[v] = group.front();
        }
    }
    for (int u = 0; u < kN; ++u)
    {
        for (int v = u + 1; v < kN; ++v)
        {
            assert((tree.min_cut(u, v)->value >= 2) == (block[u] == block[v]));
        }
    }
#ifndef SKIP_RUNTIME_CHECKS
    expect<std::out_of_range>([&]
                              {
                                  low.is_bridge(low.edge_count());
                              });
#endif
    for (std::size_t i = 0; i < low.edge_count(); ++i)
    {
        const auto [u, v] = low.edge(i);
        assert((tree.min_cut(u, v)->value == 1) == low.is_bridge(i));
    }
}

// 根に葉を足して分解を使う大きさにする。元の頂点対の全カットは小さいグラフで列挙できる。
Edges padded(int n, const Edges &edges)
{
    Edges graph = edges;
    for (int v = n; v < 32; ++v)
    {
        graph.push_back({0, v, 1});
    }
    return graph;
}

void check_padded(int n, const Edges &edges)
{
    const auto tiny = enumerate(n, edges);
    Matrix best(32, std::vector<std::uint64_t>(32, 1));
    for (int u = 0; u < n; ++u)
    {
        for (int v = u + 1; v < n; ++v)
        {
            best[u][v] = tiny[u][v];
        }
        for (int v = n; v < 32; ++v)
        {
            if (u != 0 && tiny[0][u] == 0)
            {
                best[u][v] = 0;
            }
        }
    }
    check(32, padded(n, edges), best);
}

void blocks_and_chains()
{
    // 0から出る離れた位置の平行辺をまとめる。1の行では同じ行き先でも別の辺。
    small(4, {{0, 1, 6}, {3, 0, 2}, {2, 0, 1}, {1, 0, 3}, {0, 3, 8}, {1, 3, 4}, {2, 1, 7}, {2, 3}});
    // 0と1の間で、長さの異なる3本の鎖と元の平行辺を同時にまとめられる。
    check_padded(7, {{0, 1, 10}, {1, 0, 4}, {0, 2, 6}, {2, 1, 2}, {0, 3, 3}, {3, 4, 9},
                     {4, 1, 8}, {0, 5, 2}, {5, 6, 7}, {6, 1, 4}});
    // 0-1-2を縮めた後の別経路の最小カットは2。1を葉にすると上限を超える。
    check_padded(4, {{0, 1, kMax - 2}, {1, 2, kMax - 2}, {0, 2}, {0, 3}, {3, 2}});
    expect<std::overflow_error>([]
                                {
                                    Tree tree(32, padded(4, {{0, 1, kMax - 2}, {1, 2, kMax - 1}, {0, 2}, {0, 3}, {3, 2}}));
                                });
    expect<std::overflow_error>([]
                                {
                                    Tree tree(3, Edges{{0, 1, kMax}, {0, 1}, {0, 2}, {1, 2}});
                                });
    // 平行辺の束、閉路、閉路に弦を加えた部分がそれぞれ関節点でつながる。
    check_padded(8, {{0, 2, 3}, {2, 0, 5}, {0, 2, 2}, {2, 1}, {1, 3}, {3, 2},
                     {1, 4, 7}, {4, 5, 6}, {5, 6, 3}, {6, 7, 2}, {7, 1}, {4, 7, 2}});
    std::mt19937 rng(8128);
    for (int trial = 0; trial < 160; ++trial)
    {
        const int n = 4 + trial % 5;
        Edges edges;
        for (int u = 0; u < n; ++u)
        {
            edges.push_back({u, (u + 1) % n, 1 + static_cast<int>(rng() % 20)});
        }
        for (int j = 0; j < 1 + trial % 6; ++j)
        {
            edges.push_back({static_cast<int>(rng() % n), static_cast<int>(rng() % n), 1 + static_cast<int>(rng() % 10)});
        }
        std::shuffle(edges.begin(), edges.end(), rng);
        check_padded(n, edges);
    }
}

void long_blocks()
{
    constexpr int kN = 20001;
    Edges edges;
    for (int u = 1; u < kN; ++u)
    {
        edges.push_back({u - 1, u, 4});
        edges.push_back({u, u - 1, 5});
    }
    assert(Tree(kN, edges).min_cut(0, kN - 1)->value == 9);
    edges.clear();
    for (int i = 0; i + 2 < kN; i += 2)
    {
        edges.push_back({i, i + 1, 3});
        edges.push_back({i + 1, i + 2, 5});
        edges.push_back({i + 2, i, 4});
    }
    assert(Tree(kN, edges).min_cut(0, kN - 1)->value == 7);
    edges.clear();
    for (int u = 0; u < kN; ++u)
    {
        edges.push_back({u, (u + 1) % kN, 4});
    }
    edges.push_back({0, kN / 2, 3});
    const Tree chord(kN, edges);
    assert(chord.min_cut(0, kN / 2)->value == 11);
    assert(chord.min_cut(1, kN - 1)->value == 8);
}

void deep_tree()
{
    constexpr int kN = 100000;
    Edges path;
    for (int i = 1; i < kN; ++i)
    {
        path.push_back({i - 1, i, i == kN / 2 ? 1 : 2});
    }
    const Tree tree(kN, path);
    const auto cut = tree.min_cut(kN - 1, 0).value();
    assert(cut.value == 1 && cut.edge_id == kN / 2 - 1);
    assert(tree.cut_side(cut.edge_id).size() == kN / 2);
    assert(tree.min_cut(30000, 20000)->edge_id == 20000);
    assert(tree.min_cut(99999, 50000)->edge_id == 50000);
    path.push_back({kN - 1, 0, 1});
    const Tree cycle(kN, path);
    assert(cycle.min_cut(0, kN - 1)->value == 2);
    assert(cycle.min_cut(0, kN / 3)->value == 3);
}
}

int main()
{
    boundaries();
    ownership();
    residual_capacities();
    bridges();
    unit_connectivity();
    blocks_and_chains();
    long_blocks();
    deep_tree();

    // 5頂点の全単純グラフと、4頂点で各辺がないか容量1、2の全グラフ。
    for (const int n : {4, 5})
    {
        const int radix = n == 4 ? 3 : 2;
        int cases = 1;
        for (int i = 0; i < n * (n - 1) / 2; ++i)
        {
            cases *= radix;
        }
        for (int mask = 0; mask < cases; ++mask)
        {
            int state = mask;
            Edges edges;
            for (int u = 0; u < n; ++u)
            {
                for (int v = u + 1; v < n; ++v)
                {
                    if (state % radix != 0)
                    {
                        edges.push_back({u, v, state % radix});
                    }
                    state /= radix;
                }
            }
            small(n, edges);
        }
    }

    std::mt19937_64 random(20261227);
    for (int trial = 0; trial < 720; ++trial)
    {
        const int n = trial < 710 ? 2 + static_cast<int>(random() % 7) : 16 + trial % 7;
        const int m = static_cast<int>(random() % (n * n));
        Edges edges;
        for (int i = 0; i < m; ++i)
        {
            const int u = static_cast<int>(random() % n);
            const int v = static_cast<int>(random() % n);
            edges.push_back({u, v, static_cast<std::int64_t>(random() % 23)});
        }
        check(n, edges, n <= 8 ? enumerate(n, edges) : flows(n, edges));
    }
}
