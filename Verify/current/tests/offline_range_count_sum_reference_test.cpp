// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Offline_Range_Count_Sum.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <ranges>
#include <stdexcept>
#include <vector>

namespace
{
using sirkit::offline_range_count_sum_leq;
using sirkit::RangeCountSum;
using sirkit::RangeUpperBoundQuery;

template <class T>
void check(const std::vector<T> &a, const std::vector<RangeUpperBoundQuery<T>> &queries)
{
    const auto result = offline_range_count_sum_leq(a, queries);
    assert(result.size() == queries.size());
    for (std::size_t i = 0; i < queries.size(); ++i)
    {
        const auto [left, right, upper] = queries[i];
        RangeCountSum expected{};
        for (auto j = left; j < right; ++j)
        {
            if (a[j] <= upper)
            {
                ++expected.count;
                expected.sum += a[j];
            }
        }
        assert(result[i] == expected);
    }
}

template <class T>
void reference()
{
    using Query = RangeUpperBoundQuery<T>;
    constexpr T kMin = std::numeric_limits<T>::min();
    constexpr T kMax = std::numeric_limits<T>::max();
    check<T>({}, {});
    check<T>({}, {{0, 0, kMin}, {0, 0, kMax}});
    check<T>({kMin, 0, kMax, 0, kMax}, {{1, 4, 0}, {0, 5, kMin}, {0, 5, kMax}, {5, 5, 0}, {0, 5, kMax - 1}});
    std::mt19937 random(874301);
    for (unsigned trial = 0; trial < 420; ++trial)
    {
        const std::size_t n = random() % 230, m = random() % 160;
        std::vector<T> values(n);
        const auto value = [&]
        {
            switch (trial % 6)
            {
            case 0:
                return static_cast<T>(random());
            case 1:
                return static_cast<T>(kMin + static_cast<T>(random() % 12));
            case 2:
                return static_cast<T>(kMax - static_cast<T>(random() % 8));
            case 3:
                return static_cast<T>(1 + (random() % 5000) * 131072);
            case 4:
                return random() % 2 ? kMin : kMax;
            default:
                return T{};
            }
        };
        std::generate(values.begin(), values.end(), value);
        std::vector<Query> queries;
        for (std::size_t i = 0; i < m; ++i)
        {
            auto left = random() % (n + 1), right = random() % (n + 1);
            if (left > right)
            {
                std::swap(left, right);
            }
            const auto upper =
                trial % 10 == 0 ? static_cast<T>(kMax - static_cast<T>(random() % 6)) : value();
            queries.push_back({left, right, upper});
        }
        check(values, queries);
    }

    std::vector<T> ordered(700);
    for (std::size_t i = 0; i < ordered.size(); ++i)
    {
        ordered[i] = static_cast<T>(i / 3);
    }
    std::vector<Query> ascending;
    for (std::size_t i = 0; i < 250; ++i)
    {
        ascending.push_back({i % 70, 600 + i % 100, static_cast<T>(i)});
    }
    for (int orientation = 0; orientation < 2; ++orientation)
    {
        check(ordered, ascending);
        std::reverse(ascending.begin(), ascending.end());
        check(ordered, ascending);
        std::swap(ascending[10], ascending[16]);
        check(ordered, ascending);
        std::swap(ascending[10], ascending[16]);
        std::reverse(ordered.begin(), ordered.end());
    }
    check(std::vector<T>(700, kMax), ascending);
    std::vector<T> binary(700, 123);
    binary[8] = 42;
    check(binary, ascending);

    // 標本から外れた小さいキーを先頭に置く。高い側には同じ値と連続した境界がある。
    std::vector<T> cluster(3072, kMax);
    cluster.front() = kMin;
    cluster[1534] = kMax - 4096;
    std::vector<Query> queries;
    for (unsigned i = 0; i < 144; ++i)
    {
        queries.push_back({i, cluster.size(), static_cast<T>(kMax - static_cast<T>(i % 64))});
    }
    queries.push_back({0, cluster.size(), kMin});
    queries.push_back({0, cluster.size(), kMax});
    check(cluster, queries);
    queries.assign(120, {0, cluster.size(), kMax});
    queries[3].upper = static_cast<T>(kMax - 7);
    queries[4].upper = static_cast<T>(kMax - 1);
    check(cluster, queries);

    // 各区分内では下位1ビットだけ異なる。局所整列は1段で済む。
    std::vector<T> striped(2048);
    for (std::size_t i = 0; i < striped.size(); ++i)
    {
        const auto base = i % 4 < 2 ? kMin : static_cast<T>(kMax - 1);
        striped[i] = static_cast<T>(base + static_cast<T>(i % 2));
    }
    check(striped, {{0, 2048, kMin}, {0, 2048, kMax}, {0, 2048, 0}, {1, 2047, kMax - 1}});
    queries.clear();
    for (unsigned i = 0; i < 100; ++i)
    {
        queries.push_back({0, 2048, striped[i]});
    }
    check(striped, queries);

    // 配列と照会を合わせた区分が小さいとき、1段・2段の切り替え件数の前後を試す。
    // 標本は先頭側と末尾側に分散させ、上位 11 ビットで区切られるようにする。
    for (std::size_t length : {1, 2, 23, 24, 25, 31, 32, 33})
    {
        for (bool high : {false, true})
        {
            const auto offset_key = [=](int distance)
            {
                return static_cast<T>(high ? kMax - distance : kMin + distance);
            };
            for (unsigned pattern = 0; pattern < 4; ++pattern)
            {
                std::vector<T> values;
                std::vector<Query> bounds;
                const auto half = length / 2;
                for (std::size_t i = 0; i < length; ++i)
                {
                    // 逆順と、追加・照会のキーに同じ値が複数回現れる場合。
                    const auto order = high ? i : length - 1 - i;
                    const auto distance = (pattern % 2 ? order : i % 3) * (pattern < 2 ? 1 : 4096);
                    const auto x = offset_key(static_cast<int>(distance));
                    if (i < half)
                    {
                        values.push_back(x);
                    }
                    else
                    {
                        bounds.push_back({0, 96, x});
                    }
                }
                const T low_key = kMin + (1 << 22), high_key = kMax - (1 << 22);
                while (values.size() < 96)
                {
                    values.push_back(values.size() % 2 ? high_key : low_key);
                }
                while (bounds.size() < 96)
                {
                    bounds.push_back({2, 93, bounds.size() % 2 ? low_key : high_key});
                }
                check(values, bounds);
            }
        }
    }

    // 上限の幅が15、16、17種類のとき、前方和と通常処理の境界を照合する。
    // 上位11ビットの区分の先頭・末尾では、最大上限との同値も必ず含む。
    constexpr T kBlock = static_cast<T>(1 << 21);
    for (T high : {static_cast<T>(kMin + 16), static_cast<T>(kMin + kBlock - 1),
                   static_cast<T>(kMin + kBlock), static_cast<T>(kMax - kBlock + 1), kMax})
    {
        const std::array<T, 8> pattern{kMax,
                                       kMin,
                                       high,
                                       static_cast<T>(high - 1),
                                       high,
                                       static_cast<T>(high - 16),
                                       static_cast<T>(high == kMax ? kMin : high + 1),
                                       high};
        std::vector<T> values(1024);
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            values[i] = pattern[i % pattern.size()];
        }
        for (unsigned width : {15, 16, 17})
        {
            std::vector<Query> ranges;
            for (unsigned i = 0; i < 128; ++i)
            {
                ranges.push_back({i, values.size() - i, static_cast<T>(high - static_cast<T>(i % width))});
            }
            check(values, ranges);
        }
    }

    // 標本は偶数位置だけを取る。標本にない最大キーで最後の区分まで使う。
    std::vector<T> sparse(192, kMax);
    std::vector<Query> sparse_queries(192, {0, 192, kMax});
    for (std::size_t i = 0; i < 192; i += 2)
    {
        sparse[i] = static_cast<T>(kMin + static_cast<T>(i));
        sparse_queries[i].upper = sparse[i];
    }
    check(sparse, sparse_queries);

    // 最大キーの65535個分を1語に詰める。上位の前方和は8ブロック目で木に切り替わる。
    for (std::size_t n : {65535, 65536, 65537, 524287, 524288, 524289})
    {
        std::vector<T> values(n, kMax);
        // 末尾3個で単一値・二値・整列済みの短絡経路から外す。
        values[n - 3] = kMin;
        values[n - 1] = static_cast<T>(kMax - 1);
        std::vector<Query> ranges;
        for (std::size_t i = 0; i < n; i += 65536)
        {
            for (auto end : {i, std::min(n, i + 65535), std::min(n, i + 65536)})
            {
                ranges.push_back({i, end, kMax});
                ranges.push_back({0, end, kMax});
            }
        }
        for (unsigned i = 0; i < 32; ++i)
        {
            ranges.push_back({0, n, i % 2 ? kMin : kMax});
        }
        const auto answers = offline_range_count_sum_leq(values, ranges);
        for (std::size_t i = 0; i < ranges.size(); ++i)
        {
            const auto [left, right, upper] = ranges[i];
            const auto includes = [&](std::size_t j)
            {
                return left <= j && j < right;
            };
            const auto length = upper == kMax ? right - left : std::size_t(includes(n - 3));
            auto sum = static_cast<std::int64_t>(length) * kMax;
            if (includes(n - 3))
            {
                sum += std::int64_t{kMin} - kMax;
            }
            if (upper == kMax && includes(n - 1))
            {
                --sum;
            }
            assert(answers[i].count == length);
            assert(answers[i].sum == sum);
        }
    }
}
}

int main()
{
    reference<std::uint32_t>();
    reference<std::int32_t>();
    const std::array<std::int32_t, 4> values{-1, 3, 3, -4};
    const auto view = std::views::iota(0, 4) | std::views::transform(
                                                   [](int i)
                                                   {
                                                       return RangeUpperBoundQuery<>{0, 4, i};
                                                   });
    assert((offline_range_count_sum_leq(values, view) ==
            std::vector<RangeCountSum>{{2, -5}, {2, -5}, {2, -5}, {4, 1}}));
#ifndef SKIP_RUNTIME_CHECKS
    for (auto query : {RangeUpperBoundQuery<>{3, 2, 0}, RangeUpperBoundQuery<>{0, 5, 0}})
    {
        try
        {
            (void)offline_range_count_sum_leq(values, std::array{query});
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
#endif
    const auto many =
        std::views::iota(std::size_t{}, std::size_t{1} << 31) | std::views::transform(
                                                                    [](std::size_t)
                                                                    {
                                                                        return RangeUpperBoundQuery<>{};
                                                                    });
    try
    {
        (void)offline_range_count_sum_leq(values, many);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
}
