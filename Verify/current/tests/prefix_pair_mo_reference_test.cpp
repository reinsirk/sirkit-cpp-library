// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Prefix_Pair_Mo.cpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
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

void random_tests()
{
    std::mt19937 rng(384);
    for (int t = 0; t < 1800; ++t)
    {
        const int n = t % 8 == 0 ? 0 : rng() % 17, m = t % 9 == 0 ? 0 : rng() % 19;
        Mo mo(n, m);
        const int q = t < 60 ? 127 + t : rng() % 36;
        for (int i = 0; i < q; ++i)
        {
            int x = rng() % (n + 1), y = rng() % (m + 1);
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
        check(mo, 1 + rng() % 24);
    }
}
}
int main()
{
    endpoints();
    large();
    random_tests();
}
