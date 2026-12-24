// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Graph_Isomorphism.cpp"
#include <algorithm>
#include <cassert>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Edges = std::vector<std::pair<int, int>>;
using List = std::vector<int>;

template <class E, class F>
void check_throw(F run)
{
    bool thrown = false;
    try
    {
        run();
    }
    catch (const E &)
    {
        thrown = true;
    }
    assert(thrown);
}

List identity(int n)
{
    List p(n);
    std::iota(p.begin(), p.end(), 0);
    return p;
}
Edges relabel(const Edges &events, const List &p)
{
    Edges out;
    for (auto [x, y] : events)
    {
        out.emplace_back(p[x], p[y]);
    }
    return out;
}
List matrix(int n, const Edges &edges, bool directed)
{
    List m(n * n);
    for (auto [x, y] : edges)
    {
        ++m[x * n + y];
        if (!directed && x != y)
        {
            ++m[y * n + x];
        }
    }
    return m;
}
bool brute(int n, const Edges &a, const Edges &b, bool directed, List ca, List cb)
{
    if (a.size() != b.size())
    {
        return false;
    }
    auto f = matrix(n, a, directed), g = matrix(n, b, directed);
    ca.resize(n);
    cb.resize(n);
    auto p = identity(n);
    do
    {
        bool ok = true;
        for (int i = 0; ok && i < n; ++i)
        {
            ok = ca[i] == cb[p[i]];
            for (int j = 0; ok && j < n; ++j)
            {
                ok = f[i * n + j] == g[p[i] * n + p[j]];
            }
        }
        if (ok)
        {
            return true;
        }
    } while (std::next_permutation(p.begin(), p.end()));
    return false;
}
void check(int n, const Edges &a, const Edges &b, bool want, bool directed = false, List ca = {},
           List cb = {})
{
    const auto p = sirkit::graph_isomorphism(n, a, b, directed, ca, cb);
    if (n <= 64 && !a.empty())
    {
        // 辺の本数をすべて2倍にしても同型性は変わらない。多重辺の経路も同じ答えになる。
        auto twice = [](Edges edges)
        {
            auto out = edges;
            out.insert(out.end(), edges.begin(), edges.end());
            return out;
        };
        auto aa = twice(a), bb = twice(b);
        const auto other = sirkit::graph_isomorphism(n, aa, bb, directed, ca, cb);
        assert(other.has_value() == want);
        if (other)
        {
            assert(sirkit::is_graph_isomorphism(*other, aa, bb, directed, ca, cb));
        }
    }
    assert(p.has_value() == want);
    assert(sirkit::graphs_isomorphic(n, a, b, directed, ca, cb) == want);
    if (!p)
    {
        return;
    }
    assert(p->size() == static_cast<std::size_t>(n));
    assert(sirkit::is_graph_isomorphism(*p, a, b, directed, ca, cb));
    List sorted = *p;
    std::sort(sorted.begin(), sorted.end());
    assert(sorted == identity(n));
    ca.resize(n);
    cb.resize(n);
    for (int i = 0; i < n; ++i)
    {
        assert(ca[i] == cb[(*p)[i]]);
    }
    auto normalized = [&](Edges v)
    {
        if (!directed)
        {
            for (auto &[x, y] : v)
            {
                if (y < x)
                {
                    std::swap(x, y);
                }
            }
        }
        std::sort(v.begin(), v.end());
        return v;
    };
    assert(normalized(relabel(a, *p)) == normalized(b));
}

void exhaustive(int n, bool directed)
{
    Edges pool;
    for (int i = 0; i < n; ++i)
    {
        for (int j = 0; j < n; ++j)
        {
            if (directed || i < j)
            {
                pool.emplace_back(i, j);
            }
        }
    }
    std::vector<Edges> graphs(1U << pool.size());
    for (unsigned i = 0; i < graphs.size(); ++i)
    {
        for (unsigned j = 0; j < pool.size(); ++j)
        {
            if ((i >> j) & 1U)
            {
                graphs[i].push_back(pool[j]);
            }
        }
    }
    for (const auto &a : graphs)
    {
        for (const auto &b : graphs)
        {
            if (a.size() == b.size())
            {
                check(n, a, b, brute(n, a, b, directed, {}, {}), directed);
            }
        }
    }
}

void random_graphs()
{
    std::mt19937 gen(304305);
    for (int trial = 0; trial < 1200; ++trial)
    {
        int n = 1 + gen() % 8;
        bool directed = (trial % 2 == 0);
        Edges a, b;
        int m = gen() % (n * 3 + 1);
        for (int j = 0; j < m; ++j)
        {
            a.emplace_back(gen() % n, gen() % n);
            b.emplace_back(gen() % n, gen() % n);
        }
        List ca(n), cb(n);
        List p = identity(n);
        std::shuffle(p.begin(), p.end(), gen);
        if (trial % 3 != 0)
        {
            for (int i = 0; i < n; ++i)
            {
                ca[i] = static_cast<int>(gen() % 3) - 1;
                cb[p[i]] = ca[i];
            }
        }
        if (trial % 5 != 1)
        {
            b = relabel(a, p);
            if (!b.empty() && trial % 5 == 0)
            {
                b.back().second = gen() % n;
            }
            std::shuffle(b.begin(), b.end(), gen);
            if (!directed)
            {
                for (auto &[x, y] : b)
                {
                    if (gen() % 2)
                    {
                        std::swap(x, y);
                    }
                }
            }
        }
        check(n, a, b, brute(n, a, b, directed, ca, cb), directed, ca, cb);
    }
}

void regular_graphs()
{
    Edges rook, shrikhande;
    for (int i = 0; i < 16; ++i)
    {
        for (int j = 0; j < i; ++j)
        {
            auto dx = (i / 4 - j / 4 + 4) % 4, dy = (i % 4 - j % 4 + 4) % 4;
            if (dx == 0 || dy == 0)
            {
                rook.emplace_back(i, j);
            }
            if ((dx == 0 && dy != 2) || (dy == 0 && dx != 2) || (dx == dy && dx != 2))
            {
                shrikhande.emplace_back(i, j);
            }
        }
    }
    assert(rook.size() == 48 && shrikhande.size() == 48);
    check(16, rook, shrikhande, false);
    check(16, shrikhande, rook, false, true);
    std::mt19937 g(2342);
    auto p = identity(16);
    std::shuffle(p.begin(), p.end(), g);
    check(16, rook, relabel(rook, p), true);
    check(16, shrikhande, relabel(shrikhande, p), true);

    Edges prism{{0, 1}, {1, 2}, {2, 0}, {3, 4}, {4, 5}, {5, 3}, {0, 3}, {1, 4}, {2, 5}};
    Edges bipartite{{0, 3}, {0, 4}, {0, 5}, {1, 3}, {1, 4}, {1, 5}, {2, 3}, {2, 4}, {2, 5}};
    check(6, prism, bipartite, false);
    auto join = [](Edges a, const Edges &b)
    {
        for (auto [x, y] : b)
        {
            a.emplace_back(x + 6, y + 6);
        }
        return a;
    };
    check(12, join(prism, bipartite), join(bipartite, prism), true);
    check(12, join(prism, bipartite), join(prism, prism), false);
    check(13, join(prism, bipartite), join(bipartite, prism), true);
    Edges forward, both;
    for (int i = 0; i < 5; ++i)
    {
        forward.emplace_back(i, (i + 1) % 5);
        forward.emplace_back(i, (i + 2) % 5);
        both.emplace_back(i, (i + 1) % 5);
        both.emplace_back(i, (i + 4) % 5);
    }
    check(5, forward, both, false, true);
    auto hub = [](Edges g, int center)
    {
        for (int i = 0; i < center; ++i)
        {
            g.emplace_back(i, center);
        }
        return g;
    };
    check(13, hub(join(prism, bipartite), 12), hub(join(bipartite, prism), 12), true);
    check(13, hub(join(prism, bipartite), 12), hub(join(prism, prism), 12), false);
    check(17, hub(rook, 16), hub(shrikhande, 16), false);
    check(17, hub(rook, 16), hub(relabel(rook, p), 16), true);
    // 1点を取り除くと三角形2000個。最後の2個だけを長さ6の閉路に変える。
    Edges groups;
    for (int i = 0; i < 6000; i += 3)
    {
        groups.emplace_back(i, i + 1);
        groups.emplace_back(i + 1, i + 2);
        groups.emplace_back(i + 2, i);
    }
    auto other = groups;
    std::swap(other[5996].second, other[5999].second);
    check(6001, hub(groups, 6000), hub(other, 6000), false);
    auto qlarge = identity(6001);
    std::shuffle(qlarge.begin(), qlarge.end(), g);
    check(6001, hub(groups, 6000), relabel(hub(groups, 6000), qlarge), true);
    for (int n = 4; n <= 8; ++n)
    {
        for (int t = 0; t < 60; ++t)
        {
            Edges a, b;
            auto q = identity(n);
            auto build = [&](Edges &edges)
            {
                for (int k = 0; k < 2; ++k)
                {
                    std::shuffle(q.begin(), q.end(), g);
                    for (int i = 0; i < n; ++i)
                    {
                        edges.emplace_back(i, q[i]);
                    }
                }
            };
            build(a);
            build(b);
            bool directed = (t % 2 != 0);
            check(n, a, b, brute(n, a, b, directed, {}, {}), directed);
        }
    }
}

void long_paths()
{
    constexpr int n = 10000;
    Edges path, pairs;
    auto p = identity(n);
    std::mt19937 g(32456);
    std::shuffle(p.begin(), p.end(), g);
    for (int i = 1; i < n; ++i)
    {
        path.emplace_back(i - 1, i);
        if (i % 2 != 0)
        {
            pairs.emplace_back(i - 1, i);
        }
    }
    check(n, path, relabel(path, p), true, true);
    check(n, pairs, relabel(pairs, p), true);
    path.emplace_back(n - 1, 0);
    check(n, path, relabel(path, p), true);
    auto split = path;
    std::swap(split[n / 2 - 1].second, split.back().second);
    check(n, path, split, false);
}

void contracts()
{
    using namespace sirkit;
    check(0, {}, {}, true);
    check(10, {{0, 1}, {1, 2}}, {{7, 8}, {8, 9}}, true, true, {}, List(10));
    check(10, {{0, 1}, {1, 2}}, {{7, 8}, {8, 9}}, false, true, {}, List(10, 1));
    for (int n : {63, 64, 65})
    {
        auto p = identity(n);
        std::reverse(p.begin(), p.end());
        Edges cycle;
        for (int i = 0; i < n; ++i)
        {
            cycle.emplace_back(i, (i + 1) % n);
        }
        check(n, cycle, relabel(cycle, p), true, true);
        check(n, cycle, relabel(cycle, p), true);
        auto split = cycle;
        std::swap(split[n / 2 - 1].second, split.back().second);
        check(n, cycle, split, false);
        List a = identity(n);
        check(n, cycle, relabel(cycle, p), true, true, a, p);
        Edges chorded = cycle;
        chorded.emplace_back(0, n / 2);
        check(n, chorded, relabel(chorded, p), true);
        check(n, chorded, relabel(chorded, p), true, true);
        check(n, chorded, relabel(chorded, p), true, true, a, p);
        auto split_chord = split;
        split_chord.emplace_back(0, n / 2);
        check(n, chorded, split_chord, false, true);
    }
    check(4, {{0, 1}, {2, 3}}, {{0, 1}, {1, 0}}, false);
    check(4, {{0, 1}, {2, 3}}, {{1, 0}, {3, 2}}, true, false, {0, 0, 0, 1}, {0, 0, 0, 1});
    check(4, {{0, 1}, {2, 3}}, {{0, 1}, {2, 3}}, false, false, {0, 1, 1, 0}, {0, 0, 1, 1});
    check(4, {}, {}, true, false, {}, {0, 0, 0, 0});
    check(2, {{0, 1}}, {}, false);
    check(2, {{0, 1}}, {{1, 0}}, true, true, {1, -3}, {-3, 1});
    check(2, {{0, 1}}, {{1, 0}}, false, true, {1, -3}, {1, -3});
    check(2, {{0, 1}}, {{1, 0}}, true, false, {1, -3}, {1, -3});
    check(2, {{0, 0}, {0, 1}, {0, 1}}, {{1, 1}, {1, 0}, {1, 0}}, true, true);
    check(2, {{0, 0}, {1, 1}}, {{0, 1}, {1, 0}}, false);
    check(3, {{0, 1}}, {{1, 2}}, false, false, {1, 1, 1}, {1, 1, 0});
    check(3, {{0, 1}}, {{1, 2}}, false, false, {3, 1, 1}, {0, 1, 1});
    check(3, {{0, 1}}, {{1, 2}}, false, false, {0, 1, 1}, {3, 1, 1});
    check(6, {{0, 1}, {2, 3}, {4, 5}}, {{0, 1}, {1, 2}, {3, 4}}, false);
    assert(!is_graph_isomorphism(List{0}, {}, Edges{{0, 0}}));
    assert(!is_graph_isomorphism(List{-1}, {}, {}));
    assert(!is_graph_isomorphism(List{1}, {}, {}));
    assert(!is_graph_isomorphism(List{1, 1}, {}, {}));
    assert(!is_graph_isomorphism(List{0}, {}, {}, false, {}, List{2}));
    assert(!is_graph_isomorphism(List{0, 1}, Edges{{1, 0}}, Edges{{0, 1}}, true));
    assert(!is_graph_isomorphism(List{0, 1}, Edges{{0, 0}}, Edges{{0, 1}}, true));
    assert(!is_graph_isomorphism(List{0, 1}, Edges{{0, 0}, {0, 1}}, Edges{{0, 0}, {0, 0}}, true));
    check_throw<std::invalid_argument>(
        []
        {
            graph_isomorphism(-1, {}, {});
        });
    constexpr auto limit = std::numeric_limits<int>::max();
    check_throw<std::length_error>(
        []
        {
            graph_isomorphism(limit, {}, {});
        });
    check_throw<std::length_error>(
        []
        {
            detail::check_isomorphism_sizes(1, limit, 0);
        });
    check_throw<std::length_error>(
        []
        {
            detail::check_isomorphism_sizes(1, 0, limit);
        });
#ifndef SKIP_RUNTIME_CHECKS
    check_throw<std::invalid_argument>(
        []
        {
            graph_isomorphism(3, {}, {}, false, List{1});
        });
    check_throw<std::invalid_argument>(
        []
        {
            is_graph_isomorphism(List{0}, {}, {}, true, {}, List{1, 2});
        });
    for (auto edge : Edges{{-1, 0}, {2, 1}, {1, -1}, {0, 2}})
    {
        check_throw<std::out_of_range>(
            [&]
            {
                graphs_isomorphic(2, {}, Edges{edge});
            });
        check_throw<std::out_of_range>(
            [&]
            {
                is_graph_isomorphism(List{1, 0}, Edges{edge}, {});
            });
    }
#endif
}
} // namespace

int main()
{
    contracts();
    exhaustive(4, false);
    exhaustive(3, true);
    random_graphs();
    regular_graphs();
    long_paths();
}
