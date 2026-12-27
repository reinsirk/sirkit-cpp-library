// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_INTERVAL_SET_INTERSECTIONS_DEFINED
#include "../../../Algorithm/Interval_Set_Intersections.cpp"
#endif
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Index = sirkit::IntervalSetIntersections;
using I = Index::Interval;
using Q = Index::Query;
using T = std::int64_t;
using L = std::uint64_t;
using S = std::size_t;
constexpr auto kBegin = std::numeric_limits<T>::min(), kEnd = std::numeric_limits<T>::max();
constexpr auto kFull = std::numeric_limits<L>::max();

#ifndef SKIP_RUNTIME_CHECKS
template <class Error, class F>
void raises(F f)
{
    try
    {
        f();
    }
    catch (const Error &)
    {
        return;
    }
    assert(false);
}
#endif

void extremes()
{
    Index empty;
    assert(empty.empty() && empty.size() == 0 && empty.intersections({}).empty());
    std::vector<I> parts{{1, kBegin, -3}, {1, -3, kEnd}, {0, kBegin, kEnd}, {1, kBegin, 1}, {2, -4, -1}, {2, kBegin, kBegin}, {2, 1, 4}, {2, -1, 0}, {3, kEnd, kEnd}};
    const Index index(5, parts);
    parts.clear();
    assert(!index.empty() && index.size() == 5);
    assert(index.length(0) == kFull && index.length(1) == kFull && index.length(2) == 7);
    assert(index.length(2, -2, 3) == 4 && index.length(2, -1, -1) == 0);
    assert(index.length(1, kBegin, 0) == L{1} << 63);
    assert(index.length(3) == 0 && index.length(4, kBegin, kEnd) == 0);
    assert(index.intersection(0, 1) == kFull && index.intersection(2, 0) == 7);
    std::vector<Q> queries{{0, 1}, {1, 0}, {0, 0}, {2, 1}, {1, 2}, {2, 2}, {2, 3}, {4, 4}};
    std::vector<L> want{kFull, kFull, kFull, 7, 7, 7, 0, 0};
    for (S i = 0; i < 20; ++i)
    {
        queries.emplace_back(i % 2, 1 - i % 2);
        want.push_back(kFull);
    }
    assert(index.intersections(queries) == want);
    auto copy = index;
    Index moved(std::move(copy));
    assert(copy.empty() && moved.intersections(queries) == want);
    copy = moved;
    moved = std::move(copy);
    assert(copy.empty() && moved.intersections(queries) == want);
    const auto &same = moved;
    moved = same;
    assert(moved.intersections(queries) == want);
    assert(index.intersections(std::vector<Q>{{3, 2}, {0, 2}, {3, 4}}) == (std::vector<L>{0, 7, 0}));
#ifndef SKIP_RUNTIME_CHECKS
    raises<std::out_of_range>([]
                              {
                                  Index bad(1, std::vector<I>{{1, 0, 0}});
                              });
    raises<std::invalid_argument>([]
                                  {
                                      Index bad(3, std::vector<I>{{2, 5, -5}});
                                  });
    raises<std::invalid_argument>([&]
                                  {
                                      (void)index.length(2, 1, -1);
                                  });
    raises<std::out_of_range>([&]
                              {
                                  (void)index.length(5);
                              });
    raises<std::out_of_range>([&]
                              {
                                  (void)index.intersection(1, 5);
                              });
    raises<std::out_of_range>([&]
                              {
                                  (void)index.intersections(std::vector<Q>{{4, 0}, {2, 6}});
                              });
#endif
}

// 各隣接座標の間を丸ごと覆う区間があるかを、入力を直接調べて判定する。
void verify(S n, const std::vector<I> &input, const std::vector<Q> &queries)
{
    Index index(n, input);
    std::vector<T> x{kBegin, -7, -1, 0, 1, 8, kEnd};
    for (auto i : input)
    {
        x.push_back(i.left);
        x.push_back(i.right);
    }
    std::sort(x.begin(), x.end());
    x.erase(std::unique(x.begin(), x.end()), x.end());
    std::vector<std::vector<bool>> covered(n, std::vector<bool>(x.size() - 1));
    for (S j = 1; j < x.size(); ++j)
    {
        for (auto i : input)
        {
            if (i.left <= x[j - 1] && x[j] <= i.right)
            {
                covered[i.group][j - 1] = true;
            }
        }
    }
    auto measure = [&](S a, S b, T l, T r)
    {
        L sum = 0;
        for (S j = 1; j < x.size(); ++j)
        {
            if (covered[a][j - 1] && covered[b][j - 1] && l <= x[j - 1] && x[j] <= r)
            {
                sum += static_cast<L>(x[j]) - static_cast<L>(x[j - 1]);
            }
        }
        return sum;
    };
    for (S i = 0; i < n; ++i)
    {
        assert(index.length(i) == measure(i, i, kBegin, kEnd));
        assert(index.length(i, -7, 8) == measure(i, i, -7, 8));
        assert(index.length(i, kBegin, -1) == measure(i, i, kBegin, -1));
    }
    auto result = index.intersections(queries);
    assert(result.size() == queries.size());
    for (S j = 0; j < queries.size(); ++j)
    {
        auto [a, b] = queries[j];
        assert(result[j] == measure(a, b, kBegin, kEnd));
        assert(index.intersection(a, b) == result[j]);
    }
}

void switch_paths()
{
    std::vector<I> v{{0, -1, 3}, {1, 1, 5}};
    std::vector<Q> qs;
    for (S a = 0; a < 4; a++)
    {
        for (S b = 0; b < 4; b++)
        {
            qs.emplace_back(a, b);
        }
    }
    verify(4, v, qs);
    for (S i = 0; i < 110; ++i)
    {
        v.push_back({i < 12 ? 0u : 1u, T(i) * 4 + 9, T(i) * 4 + 11});
    }
    v.push_back({3, 8, 92});
    verify(4, v, qs);
    std::vector<Q> equal(14, {0, 1});
    verify(4, v, equal);
    for (S g = 0; g < 10; g++)
    {
        v.push_back({g + 4, 8, 15});
    }
    for (S i = 0; i < 10; ++i)
    {
        equal.push_back({0, i + 4});
    }
    verify(14, v, equal);
    for (S i = 0; i < 450; ++i)
    {
        v.push_back({14, T(i) * 3, T(i) * 3 + 1});
    }
    verify(15, v, equal);
}

void distributions()
{
    constexpr S n = 38;
    std::vector<I> intervals{{0, kBegin, -1}, {0, 1800, kEnd}, {1, kBegin, kEnd}};
    for (S i = 0; i < n; ++i)
    {
        for (T t = static_cast<T>(i); t < 1800; t += static_cast<T>(5 + i * i))
        {
            intervals.push_back({i, t, t + 3});
        }
    }
    std::vector<Q> pairs;
    for (S a = 0; a < n; ++a)
    {
        for (S b = 0; b < n; ++b)
        {
            pairs.emplace_back(a, b);
        }
    }
    verify(n, intervals, pairs);
    verify(n, intervals, {{0, 1}, {3, 0}, {1, 3}, {2, 5}, {20, 21}, {0, 0}, {37, 37}});
    verify(n, {}, pairs);
    for (S count : {1, 7, 8, 9, 36, 37, 38, 80})
    {
        pairs.resize(count);
        for (S j = 0; j < count; ++j)
        {
            pairs[j] = {j % n, 0};
        }
        verify(n, intervals, pairs);
    }
}
void random_test()
{
    std::mt19937_64 gen(365);
    for (S it = 0; it < 550; ++it)
    {
        S n = 1 + gen() % 15;
        std::vector<I> input;
        std::vector<Q> queries;
        S m = gen() % 100;
        for (S j = 0; j < m; ++j)
        {
            auto l = static_cast<T>(gen() % 65) - 32;
            auto r = l + static_cast<T>(gen() % 12);
            input.push_back({gen() % n, l, r});
            if (gen() % 5 == 0)
            {
                input.push_back(input.back());
            }
        }
        auto q = gen() % 220;
        for (S j = 0; j < q; ++j)
        {
            queries.emplace_back(gen() % n, gen() % n);
        }
        verify(n, input, queries);
    }
}
}
int main()
{
    extremes();
    switch_paths();
    distributions();
    random_test();
}
