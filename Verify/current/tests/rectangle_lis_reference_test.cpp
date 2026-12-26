// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Rectangle_LIS.cpp"
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>

namespace
{
using Value = std::int64_t;
using Values = std::vector<Value>;
using Query = sirkit::RectangleLISQuery;
using Queries = std::vector<Query>;
constexpr auto kMin = std::numeric_limits<Value>::min();
constexpr auto kMax = std::numeric_limits<Value>::max();

// 残った各位置で終わる増加部分列の最大長を、それより前の全位置から求める。
void check(const Values &v, const Queries &queries)
{
    const auto answer = sirkit::rectangle_lis_lengths(v, queries);
    assert(answer.size() == queries.size());
    std::vector<std::size_t> dp(v.size());
    for (std::size_t id = 0; id < queries.size(); ++id)
    {
        const auto [left, right, lo, hi] = queries[id];
        std::size_t best = 0;
        for (auto i = left; i < right; ++i)
        {
            dp[i] = 0;
            if (lo <= v[i] && v[i] <= hi)
            {
                dp[i] = 1;
                for (auto j = left; j < i; ++j)
                {
                    if (v[j] < v[i])
                    {
                        dp[i] = std::max(dp[i], dp[j] + 1);
                    }
                }
                best = std::max(best, dp[i]);
            }
        }
        assert(answer[id] == best);
    }
}

void check_small()
{
    check({}, {});
    check({kMax, kMin, kMin, -1, kMax, 0, kMax},
          {{0, 7}, {1, 7, kMin, kMin}, {0, 6, kMax}, {0, 6, 0, -1}, {0, 5, kMin, -1}, {7, 7}});
    for (std::size_t n = 0; n <= 6; ++n)
    {
        Queries queries;
        for (std::size_t l = 0; l <= n; ++l)
        {
            for (auto r = l; r <= n; ++r)
            {
                for (Value lo = -1; lo <= static_cast<Value>(n); ++lo)
                {
                    for (Value hi = -1; hi <= static_cast<Value>(n); ++hi)
                    {
                        queries.push_back({l, r, lo, hi});
                    }
                }
            }
        }
        Values v(n);
        std::iota(v.begin(), v.end(), 0);
        do
        {
            check(v, queries);
        } while (std::next_permutation(v.begin(), v.end()));
    }
}

void check_grouping()
{
    Values v(257);
    for (std::size_t i = 0; i < v.size(); ++i)
    {
        v[i] = static_cast<Value>((i * 57) % 121) - 60;
    }
    v[0] = kMax;
    v[1] = kMin;
    Queries by_start, by_band, left_fixed, right_fixed;
    for (std::size_t i = 0; i < 96; ++i)
    {
        const auto l = i % 35, r = v.size() - i % 51;
        const auto t = static_cast<Value>(i);
        by_start.push_back({i % 2, r, -30 + t % 4, t});
        by_band.push_back({l, r, i & 1 ? kMin : -10, i & 2 ? kMax : 40});
        left_fixed.push_back({1, r, t - 70, t - 3});
        right_fixed.push_back({l, v.size(), t - 50, t + 1});
    }
    check(v, by_start);
    check(v, by_band);
    check(v, left_fixed);
    check(v, right_fixed);
    for (auto &q : by_band)
    {
        q.minimum = 100;
        q.maximum = 200;
    }
    check(v, by_band); // 絞り込んだ列が空
    std::sort(v.begin(), v.end());
    check(v, left_fixed);
    check(v, by_band);
    std::reverse(v.begin(), v.end());
    check(v, right_fixed);
    by_band.push_back({0, v.size() - 1, kMin, kMin});
    check(v, by_band);
    // 長い照会が 65 個で、その総長が元の列の 3 倍に達する境界をまたぐ。
    v.resize(65 * 129 / 3, 1);
    check(v, Queries(65, {3, 132}));
    v.push_back(1);
    check(v, Queries(65, {3, 132}));
}

void check_sweep()
{
    std::mt19937 random(295409);
    for (Value distinct : {7, 31, 32, 33, 63, 64, 65, 127, 128, 129, 255})
    {
        Values v(321);
        for (std::size_t i = 0; i < v.size(); ++i)
        {
            v[i] = static_cast<Value>(i) % distinct;
        }
        std::shuffle(v.begin(), v.end(), random);
        Queries queries{{0, v.size()}, {1, 129}, {2, 131}, {8, 310, distinct}};
        for (int i = 0; i < 160; ++i)
        {
            const auto lo = static_cast<Value>(random()) % distinct;
            const auto hi = lo + static_cast<Value>(random()) % (distinct - lo);
            queries.push_back({random() % 90, v.size() - random() % 90, lo, hi});
        }
        check(v, queries);
    }

    // 偶数と奇数を左右に分ける。両側から同じ値域に長い増加列が伸びる。
    // 同じ照会と片側だけが違う照会を混ぜ、作業領域を再利用しても答えが変わらないか調べる。
    Values v(512);
    for (std::size_t i = 0; i < v.size(); ++i)
    {
        v[i] = static_cast<Value>((2 * i) % v.size() + i / (v.size() / 2));
    }
    Queries queries(12, {0, v.size()});
    for (std::size_t i = 0; i < 80; ++i)
    {
        const auto t = static_cast<Value>(i);
        queries.push_back({0, v.size() - i});
        queries.push_back({i, v.size(), t, 450 - t});
        queries.push_back({i, v.size() / 2, 0, 320 - t});
        queries.push_back({v.size() / 2 + i, v.size(), t, 320});
    }
    std::shuffle(queries.begin(), queries.end(), random);
    check(v, queries);

    // 両側の長さを 32 以上 128 未満にし、値域ごとに保存する枠が少ない場合も調べる。
    Values interleaved(192);
    for (std::size_t i = 0; i < interleaved.size(); ++i)
    {
        interleaved[i] = static_cast<Value>(2 * (i % 96) + i / 96);
    }
    Queries alternating;
    for (std::size_t i = 0; i < 96; ++i)
    {
        alternating.push_back({i % 12, 192 - i % 7, 0, static_cast<Value>(191 - i % 8)});
    }
    check(interleaved, alternating);

    // 中央をまたぐ照会だけなら 64 個。左・右に完全に収まる照会も同時に渡す。
    queries = {{0, 256}, {256, 512}};
    for (std::size_t i = 0; i < 64; ++i)
    {
        queries.push_back({i, i + 257, static_cast<Value>(i)});
    }
    check(v, queries);
}

void check_temporary_profiles()
{
    // 左半分は 128..255、右半分は 0..127。左の長さは常に 64 で、右は下限ごとに変わる。
    // 右の照会ごとに使い回す節点番号をキャッシュのキーにすると別の照会と混同する。
    Values v(256);
    for (std::size_t i = 0; i < v.size(); ++i)
    {
        v[i] = static_cast<Value>((i + 128) % 256);
    }
    Queries queries{{0, 255}};
    for (Value lo = 1; lo <= 80; ++lo)
    {
        queries.push_back({64, 256, lo});
    }
    check(v, queries);
}

void check_large()
{
    constexpr std::size_t n = 200'000;
    Values v(n);
    std::iota(v.begin(), v.end(), 0);
    Queries queries;
    std::vector<std::size_t> expected;
    std::mt19937 random(9321);
    for (std::size_t i = 0; i < n; ++i)
    {
        const std::size_t l = random() % (n + 1), r = l + random() % (n - l + 1);
        const std::size_t lo = random() % n, hi = random() % n;
        queries.push_back({l, r, static_cast<Value>(lo), static_cast<Value>(hi)});
        const auto a = std::max(l, lo), b = std::min(r, hi + 1);
        expected.push_back(a < b ? b - a : 0);
    }
    assert(sirkit::rectangle_lis_lengths(v, queries) == expected);
}

void check_bounds()
{
    Query empty;
    check({}, {empty});
    // 上限を超える配列を確保せず、要素数・節点番号を検査する箇所を直接通す。
    for (auto limit : {std::size_t{1} << 30, std::size_t{UINT32_MAX} - 4096})
    {
        sirkit::detail::check_rectangle_lis_size(limit, limit);
        try
        {
            sirkit::detail::check_rectangle_lis_size(limit + 1, limit);
            assert(false);
        }
        catch (const std::length_error &)
        {
        }
    }
#ifndef SKIP_RUNTIME_CHECKS
    for (const auto q : {Query{1, 0}, Query{0, 2}, Query{2, 2, 1, 0}})
    {
        try
        {
            (void)sirkit::rectangle_lis_lengths(Values{0}, Queries{{0, 1}, q});
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
#endif
}
} // namespace

int main()
{
    check_small();
    check_grouping();
    check_sweep();
    check_temporary_profiles();
    check_large();
    check_bounds();
}
