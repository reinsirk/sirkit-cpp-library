// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Weighted_Antichain.cpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
using sirkit::maximum_weight_antichain;
using Weight = std::int64_t;
using Edges = std::vector<std::pair<int, int>>;
constexpr auto max_weight = std::numeric_limits<Weight>::max();
constexpr auto min_weight = std::numeric_limits<Weight>::min();

template <class Exception, class Function>
void must_throw(Function f)
{
    try
    {
        f();
    }
    catch (const Exception &)
    {
        return;
    }
    assert(false);
}

// ワーシャル法で比較可能な頂点対を求めてから、全頂点集合を列挙する。
void check(const std::vector<Weight> &w, const Edges &edges)
{
    const int n = static_cast<int>(w.size());
    std::vector<unsigned> reach(n);
    for (auto [u, v] : edges)
    {
        reach[u] |= 1u << v;
    }
    for (int k = 0; k < n; ++k)
    {
        for (int i = 0; i < n; ++i)
        {
            if (reach[i] >> k & 1u)
            {
                reach[i] |= reach[k];
            }
        }
    }
    auto valid = [&](unsigned set)
    {
        for (int i = 0; i < n; ++i)
        {
            if ((set >> i & 1u) && (reach[i] & (set ^ (1u << i))))
            {
                return false;
            }
        }
        return true;
    };
    Weight optimum = 0;
    for (unsigned set = 1; set < (1u << n); ++set)
    {
        if (!valid(set))
        {
            continue;
        }
        Weight value = 0;
        for (int i = 0; i < n; ++i)
        {
            if ((set >> i & 1u) && w[i] > 0)
            {
                if (w[i] > max_weight - value)
                {
                    must_throw<std::overflow_error>([&]
                                                    {
                                                        static_cast<void>(maximum_weight_antichain(w, edges));
                                                    });
                    return;
                }
                value += w[i];
            }
        }
        optimum = std::max(optimum, value);
    }
    const auto [value, vertices] = maximum_weight_antichain(w, edges);
    unsigned set = 0;
    Weight total = 0;
    int last = -1;
    for (int v : vertices)
    {
        assert(last < v && v < n && w[v] > 0 && total <= max_weight - w[v]);
        last = v;
        set |= 1u << v;
        total += w[v];
    }
    assert(value == optimum && total == value && valid(set));
}
void bounds()
{
    constexpr auto limit = std::numeric_limits<int>::max() - 2;
    using sirkit::detail::weighted_antichain::check_size;
    check_size(limit / 3, limit % 3);
    must_throw<std::length_error>([]
                                  {
                                      check_size(limit / 3 + 1, 0);
                                  });
    must_throw<std::length_error>([]
                                  {
                                      check_size(1, limit - 2);
                                  });
#ifndef SKIP_RUNTIME_CHECKS
    for (auto [u, v] : Edges{{0, -1}, {0, 2}, {2, 0}, {-1, 0}})
    {
        must_throw<std::out_of_range>([=]
                                      {
                                          static_cast<void>(maximum_weight_antichain({0, 0}, {{u, v}}));
                                      });
    }
#endif
    check({}, {});
    check({min_weight, -1, 0}, {{0, 1}, {1, 2}, {2, 0}});
    check({max_weight, max_weight}, {{0, 1}, {1, 0}});
    check({max_weight, 1}, {});
    // 一度に送れる量を超えても、正の重みの頂点同士はすべて比較できる。
    check({max_weight, 0, max_weight, 0, max_weight, 0, max_weight, 0},
          {{0, 1}, {0, 7}, {1, 2}, {7, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 6}});
    check({max_weight, 0, max_weight - 1, 0, max_weight, 0, max_weight, 0},
          {{0, 1}, {0, 7}, {1, 2}, {7, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 6}});
    check({max_weight, 1, 1}, {{0, 1}, {2, 1}});
    check({max_weight, max_weight, max_weight, max_weight}, {{0, 1}, {1, 2}, {2, 3}, {1, 3}});
    // 元の正の重みも、経路をつないだ最大流も uint64_t には収まらない。
    const auto half = max_weight / 2;
    check({half, half, 1, half, half, 1, half, half, 1, half, half, 1},
          {{0, 3}, {0, 4}, {1, 4}, {2, 5}, {3, 6}, {4, 7}, {5, 8}, {6, 9}, {7, 10}, {8, 11}});
    check({max_weight, max_weight, 0, max_weight, max_weight}, {{0, 2}, {1, 2}, {2, 3}, {2, 4}});
    check({max_weight, max_weight, 0, 0, max_weight, max_weight}, {{0, 2}, {1, 2}, {2, 3}, {3, 4}, {3, 5}});
}
void small()
{
    for (unsigned bits = 0; bits < (1u << 12); ++bits)
    {
        unsigned k = 0;
        Edges e;
        for (int i = 0; i < 4; ++i)
        {
            for (int j = 0; j < 4; ++j)
            {
                if (i != j && (bits >> k++ & 1u))
                {
                    e.emplace_back(i, j);
                }
            }
        }
        check({7, 11, 19, 0}, e);
        check({max_weight - 3, 2, -5, 2}, e);
    }
    std::mt19937 rng(354);
    for (int it = 0; it < 3000; ++it)
    {
        const int n = 1 + static_cast<int>(rng() % 10);
        std::vector<int> p(n);
        std::iota(p.begin(), p.end(), 0);
        std::shuffle(p.begin(), p.end(), rng);
        std::vector<Weight> w(n);
        for (auto &x : w)
        {
            x = Weight(rng() % 17) - 5;
            if (it % 5 == 0 && x > 0)
            {
                x = max_weight / x;
            }
        }
        Edges e;
        for (int i = 0; i < n; ++i)
        {
            for (int j = it % 4 ? i : 0; j < n; ++j)
            {
                if (rng() % 4 == 0)
                {
                    e.emplace_back(p[i], p[j]);
                    if (rng() % 4 == 0)
                    {
                        e.emplace_back(p[i], p[j]);
                    }
                }
            }
        }
        check(w, e);
    }
}
void large()
{
    constexpr int n = 50000;
    Edges e;
    for (int i = 1; i < n; ++i)
    {
        e.emplace_back(i - 1, i);
    }
    assert(maximum_weight_antichain(std::vector<Weight>(n, max_weight), e).weight == max_weight);
    e.clear();
    for (int i = 1; i < n; ++i)
    {
        e.emplace_back(i, (i - 1) / 2);
    }
    for (int pass = 0; pass < 2; ++pass)
    {
        assert(maximum_weight_antichain(std::vector<Weight>(n, 1), e).weight == n / 2);
        for (auto &edge : e)
        {
            std::swap(edge.first, edge.second);
        }
    }
    // 全ての上位集合を辺で結んでも、1 要素ずつ足すときと同じ最大反鎖になる。
    e.clear();
    for (int i = 0; i < 256; ++i)
    {
        for (int j = i; j; j = (j - 1) & i)
        {
            e.emplace_back((j - 1) & i, i);
        }
    }
    const auto family = maximum_weight_antichain(std::vector<Weight>(256, 1), e);
    assert(family.weight == 70);
    for (int x : family.vertices)
    {
        for (int y : family.vertices)
        {
            assert(x == y || (x & y) != x);
        }
    }
    // 密な二部グラフ。色の違う頂点対はすべて比較可能。
    e.clear();
    for (int i = 0; i < 16; ++i)
    {
        for (int j = 16; j < 32; ++j)
        {
            e.emplace_back(i, j);
        }
    }
    assert(maximum_weight_antichain(std::vector<Weight>(32, 3), e).weight == 48);
    // 各層の同じ添字で 1000 本の鎖に分割でき、1 層すべてを選べる。
    // 2 層なら長さ 2 の経路がなく、3 層なら行列の領域が大きすぎる。
    e.clear();
    for (int i = 0; i < 1000; ++i)
    {
        for (int j = 0; j < 8; ++j)
        {
            e.emplace_back(i, 1000 + (i + j) % 1000);
        }
    }
    assert(maximum_weight_antichain(std::vector<Weight>(2000, 1), e).weight == 1000);
    for (int i = 0; i < 8000; ++i)
    {
        e.emplace_back(e[i].first + 1000, e[i].second + 1000);
    }
    assert(maximum_weight_antichain(std::vector<Weight>(3000, 1), e).weight == 1000);
}
} // namespace
int main(int argc, char **argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "invalid")
    {
        static_cast<void>(maximum_weight_antichain({0}, {{1, 0}}));
        return 1;
    }
    bounds();
    small();
    large();
}
