// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Prefix_Pair_Mo.cpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>

namespace
{
using Mo = sirkit::PrefixPairMo;
using Query = Mo::Query;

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

std::vector<std::size_t> check_order(const Mo &mo, int width)
{
    const auto ids = mo.order(width);
    assert(ids.size() == mo.query_count());
    std::vector<std::size_t> reference(ids.size());
    std::iota(reference.begin(), reference.end(), std::size_t{});
    if (width > 0)
    {
        // 幅指定時の同順位は登録順。手でブロックを走査する代わりに、安定な比較ソートで比べる。
        std::stable_sort(reference.begin(), reference.end(), [&](auto i, auto j)
                         {
                             const auto a = mo.query(i), b = mo.query(j);
                             if (a.first / width != b.first / width)
                             {
                                 return a.first / width < b.first / width;
                             }
                             return a.first / width % 2 == 0 ? a.second < b.second : a.second > b.second;
                         });
        assert(reference == ids);
    }
    else
    {
        auto all = ids;
        std::sort(all.begin(), all.end());
        assert(reference == all);
    }
    return ids;
}

// 追加と削除の直前に両方の長さを調べる。集計は二重ループでその都度計算し直す。
void check(const Mo &mo, int width)
{
    const auto order = check_order(mo, width);
    const auto points = mo.queries();
    assert(points.size() == order.size());
    Query active{};
    std::size_t done = 0;
    int value = 0;
    const auto pair_cost = [](int i, int j)
    {
        return (7 * i + j * 5 + i * j) % 19 - 10;
    };
    auto target = [&]()
    {
        return points[order.at(done)];
    };
    const auto last = mo.run(
        [&](int i)
        {
            assert(i == active.first && i < target().first && active.second <= target().second);
            for (int j = 0; j < active.second; ++j)
            {
                value += pair_cost(i, j);
            }
            ++active.first;
        },
        [&](int i)
        {
            assert(i == active.first - 1 && i >= target().first);
            for (int j = 0; j < active.second; ++j)
            {
                value -= pair_cost(i, j);
            }
            --active.first;
        },
        [&](int j)
        {
            assert(j == active.second && j < target().second && active.first == target().first);
            for (int i = 0; i < active.first; ++i)
            {
                value += pair_cost(i, j);
            }
            ++active.second;
        },
        [&](int j)
        {
            assert(j == active.second - 1 && j >= target().second && active.first <= target().first);
            for (int i = 0; i < active.first; ++i)
            {
                value -= pair_cost(i, j);
            }
            --active.second;
        },
        [&](std::size_t id)
        {
            assert(id == order.at(done) && active == mo.query(id));
            int expected = 0;
            for (int i = 0; i < points[id].first; ++i)
            {
                for (int j = 0; j < points[id].second; ++j)
                {
                    expected += pair_cost(i, j);
                }
            }
            assert(expected == value);
            ++done;
        },
        width);
    assert(done == points.size() && last == active);
    assert(mo.order(width) == order);
}

void endpoints()
{
    Mo mo(8, 11);
    assert(mo.empty() && mo.first_size() == 8 && mo.second_size() == 11);
    check(mo, 0);
    mo.reserve_queries(12);
    const auto id = mo.add_query(0, 0);
    assert(id == 0 && !mo.empty());
    check(mo, 1);
    mo.add_query(3, 0);
    mo.add_query(3, 0);
    mo.add_query(8, 11);
    assert((mo.order() == std::vector<std::size_t>{0, 1, 2, 3}));
    auto copy = mo;
    mo.clear_requests();
    assert(mo.empty());
    mo.add_query(8, 11);
    mo.add_query(0, 0);
    mo.add_query(0, 11);
    mo.add_query(8, 0);
    check(mo, 0);
    check(copy, 8);
    const auto stop = [](auto)
    {
        throw std::runtime_error("interrupted");
    };
    const auto pass = [](auto)
    {
    };
    must_throw<std::runtime_error>([&]
                                   {
                                       mo.run(stop, pass, pass, pass, pass);
                                   });
    must_throw<std::runtime_error>([&]
                                   {
                                       mo.run(pass, pass, pass, pass, stop);
                                   });
    check(mo, 3);
#ifndef SKIP_RUNTIME_CHECKS
    must_throw<std::invalid_argument>([]
                                      {
                                          Mo bad(-1, 1);
                                      });
    must_throw<std::invalid_argument>([]
                                      {
                                          Mo bad(2, -1);
                                      });
    must_throw<std::invalid_argument>([&]
                                      {
                                          (void)mo.order(-1);
                                      });
    must_throw<std::out_of_range>([&]
                                  {
                                      (void)mo.query(mo.query_count());
                                  });
    for (auto [x, y] : std::vector<Query>{{-1, 0}, {9, 0}, {0, -1}, {0, 12}})
    {
        must_throw<std::out_of_range>([&]
                                      {
                                          mo.add_query(x, y);
                                      });
    }
    assert(mo.query_count() == 4);
#endif
}

void large()
{
    // 下位の桁が全て同じでも、上の桁でブロックを整列する。
    constexpr int max = std::numeric_limits<int>::max();
    Mo spaced(1024, 1);
    for (int i = 0; i < 512; ++i)
    {
        spaced.add_query(1024 - 2 * i, 1);
    }
    check_order(spaced, 1);
    // 端点の差はintに収まるが、1回の移動距離がintの最大値を超える。
    Mo wide(max, max);
    wide.add_query(max, max);
    wide.add_query(0, 0);
    check_order(wide, 0);
    std::mt19937 rng(386);
    for (int i = 0; i < 10000; ++i)
    {
        wide.add_query(int(rng() & max), int(rng() & max));
    }
    for (int w : {0, 1, 257, max})
    {
        check_order(wide, w);
    }
    // 両列が同じ順で動くときは、初期位置から戻らずに到達できる。
    Mo diagonal(10000, 10000);
    for (int i = 10000; i >= 0; --i)
    {
        diagonal.add_query(i, i);
    }
    int updates = 0;
    auto count = [&](int)
    {
        ++updates;
    };
    diagonal.run(count, count, count, count, [](auto)
                 {
                 });
    assert(updates == 20000);
}

std::int64_t moves(const Mo &mo)
{
    Query previous{};
    std::int64_t result = 0;
    for (const auto id : check_order(mo, 0))
    {
        const auto p = mo.query(id);
        result += std::abs(p.first - previous.first);
        result += std::abs(p.second - previous.second);
        previous = p;
    }
    return result;
}

void boundary_keys()
{
    constexpr int max = std::numeric_limits<int>::max();
    std::mt19937 rng(38499);
    for (int width : {1, 2, 3, 5, 7, 17, 127, 128, 129, 511, 1023, 1024, 1025, 65535, 65536, 65537,
                      max / 3, max / 2, max / 2 + 1, max / 2 + 2, max - 1, max})
    {
        // ブロックの境界の前後と、最後の不完全なブロックを含める。
        Mo mo(max, max);
        const auto count = max / width;
        for (int block : {0, 1, count / 2, count - 1, count})
        {
            const auto edge = std::int64_t(block) * width;
            for (auto x : {edge - 1, edge, edge + 1, std::int64_t(max)})
            {
                if (x < 0 || x > max)
                {
                    continue;
                }
                for (int y : {0, max, 0, max / 2, 1, 255, 256, 257, max})
                {
                    mo.add_query(int(x), y);
                }
            }
        }
        check_order(mo, width);
    }
    for (int q : {255, 256, 257, 65535, 65536, 65537})
    {
        // 座標の桁数が同じでも、ID の桁数によって 64 ビットの境界をまたぐ。
        constexpr int limit = (1 << 24) - 1;
        Mo mo(limit, limit);
        mo.reserve_queries(static_cast<std::size_t>(q));
        for (int i = 0; i < q; ++i)
        {
            mo.add_query(int(rng() & limit), int(rng() & limit));
        }
        check_order(mo, 1);
    }
    // キーが ID と同じワードに収まらない場合も、同じキーの照会は登録順に並ぶ。
    Mo wide(max, max);
    for (int i = 0; i < 17; ++i)
    {
        wide.add_query(i % 3 == 2 ? 0 : max, i % 2 == 1 ? max : 0);
        if (i >= 14)
        {
            check_order(wide, 1);
        }
    }
    // 共通の上位ビットを除くと、全件が同一か、残りが 1 桁または 2 桁になる。
    for (int mask : {0, 63, 255, 511, 1023, 65535})
    {
        Mo sweep(max, max);
        for (int i = 0; i < 1536; ++i)
        {
            sweep.add_query(max, max - ((i * 137) & mask));
        }
        check_order(sweep, 1);
        check_order(sweep, 2);
    }
    Mo single(max, max);
    for (int i = 0; i < 384; ++i)
    {
        single.add_query(i, 7);
    }
    check_order(single, max);
    Mo gaps(max, max);
    for (int i = 0; i < 600; ++i)
    {
        gaps.add_query((i % 2 == 0 ? 1 : 0) << 30, (i % 3 == 0 ? 1 : 0) << 30);
    }
    check_order(gaps, 1);
    // 座標の一部のビットだけが変わり、下位の桁と上位の桁の間に空きがある。
    for (int width : {1, 2, 257, 1 << 27})
    {
        Mo sparse(max, max);
        for (int i = 0; i < 2000; ++i)
        {
            sparse.add_query(int(rng() & 0x30000ffu), int(rng() & 0x4001ff80u));
        }
        check_order(sparse, width);
    }
}

void paths()
{
    constexpr int max = std::numeric_limits<int>::max();
    for (int n : {14, max / 4, max / 4 + 1, max})
    {
        Mo rising(n, n), falling(n, n), horizontal(n, n), vertical(n, n);
        for (int i = 0; i <= 160; ++i)
        {
            const int x = int(std::int64_t(n) * i / 160);
            rising.add_query(x, x);
            falling.add_query(n - x, n - x);
            horizontal.add_query((i % 2 == 0) ? x : n - x, n);
            vertical.add_query(n, (i % 2 == 0) ? n - x : x);
        }
        for (auto mo : {&rising, &falling, &horizontal, &vertical})
        {
            assert(moves(*mo) == 2LL * n);
        }
    }
    // 交互に離れた点を経由しても、各端点の差は int で表せる。
    for (int n : {20, max / 4, max / 4 + 1, max})
    {
        Mo corners(n, n);
        for (int i = 0; i < 300; ++i)
        {
            corners.add_query(i % 2 == 0 ? 0 : n, i % 3 == 0 ? 0 : n);
        }
        assert(moves(corners) == 3LL * n);
    }
}

void levels()
{
    constexpr int max = std::numeric_limits<int>::max();
    constexpr int gap = 1000000;
    std::mt19937 rng(38401);
    // 座標が int の上限に近くても、2 段で必要な横移動は max - 1 + 2 回。
    for (int count : {6, 7, 40, 129})
    {
        Mo narrow(max, max);
        for (int j = 0; j < 2; ++j)
        {
            for (int i = 0; i < count; ++i)
            {
                narrow.add_query(max - i % 2, max - gap + j * gap);
            }
        }
        assert(moves(narrow) == 2LL * max + 1);
    }
    for (int rows : {2, 3})
    {
        for (int n : {30, (1 << 20) + 15, max})
        {
            for (int count : {12, 16, 17, 127, 128, 129, 521})
            {
                // 第2座標で大きく離した各段を往復せず、両端を交互に訪れれば下限に一致する。
                Mo mo(n, (rows - 1) * gap);
                for (int j = 0; j < rows; ++j)
                {
                    const int left = n - 30 + j, right = n - j;
                    for (int i = 0; i < count; ++i)
                    {
                        int x = left + int(rng() % unsigned(right - left + 1));
                        if (i == 0)
                        {
                            x = right;
                        }
                        if (i == 1)
                        {
                            x = left;
                        }
                        mo.add_query(x, j * gap);
                    }
                }
                const auto expected = std::int64_t(n) + 29 + (rows == 3 ? 27 : 0) + (rows - 1) * gap;
                assert(moves(mo) == expected);
                check_order(mo, max);
            }
        }
    }
}

void random_tests()
{
    std::mt19937 rng(384);
    for (int t = 0; t < 1800; ++t)
    {
        const int n = t % 8 == 0 ? 0 : int(rng() % 17), m = t % 9 == 0 ? 0 : int(rng() % 19);
        Mo mo(n, m);
        const int q = t < 60 ? 127 + t : int(rng() % 36);
        for (int i = 0; i < q; ++i)
        {
            int x = int(rng() % unsigned(n + 1)), y = int(rng() % unsigned(m + 1));
            if (t % 7 == 0)
            {
                x = n;
            }
            if (t % 11 == 0)
            {
                y = m;
            }
            const auto id = mo.add_query(x, y);
            assert(id == static_cast<std::size_t>(i));
        }
        check(mo, 0);
        check(mo, 1 + int(rng() % 24));
    }
}
}
int main()
{
    endpoints();
    large();
    boundary_keys();
    paths();
    levels();
    random_tests();
}
