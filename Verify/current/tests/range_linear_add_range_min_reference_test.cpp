// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Range_Linear_Add_Range_Min.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

int main()
{
    using sirkit::RangeLinearAddRangeMin;
    using I = std::int64_t;
    constexpr I kLow = std::numeric_limits<I>::min();
    constexpr I kHigh = std::numeric_limits<I>::max();
    constexpr I kLargeStep = I{1} << 62;

    RangeLinearAddRangeMin empty;
    assert(empty.size() == 0 && !empty.range_min(0, 0));
    empty.range_add(0, 0, kHigh, kHigh);

    // 累積傾きの絶対値が64ビットを超えても、両端の値はint64_tに収まる。
    const std::array<I, 9> positive_values{kHigh, kLow, 0, 0};
    RangeLinearAddRangeMin positive(positive_values);
    positive.range_add(0, 2, kHigh, -kHigh);
    positive.range_add(0, 2, kHigh, -kHigh);
    positive.range_add(0, 2, kHigh, 0);
    assert(positive.range_min(0, 2) == -kHigh);
    assert(positive.range_min(1, 2) == -1);
    positive.range_add(0, 1, 0, kHigh);
    assert(positive.range_min(0, 2) == -1);
    positive.range_add(0, 2, 0, 5);
    positive.range_add(1, 2, 0, 1);
    assert(positive.range_min(0, 2) == 5);

    const std::array<I, 9> negative_values{kLow, kHigh, kLow, kLow};
    RangeLinearAddRangeMin negative(negative_values);
    negative.range_add(0, 2, kLow, kHigh);
    negative.range_add(0, 2, kLow, kHigh);
    negative.range_add(0, 2, kLow, 0);
    assert(negative.range_min(0, 2) == -3);
    assert(negative.range_min(0, 1) == kHigh - 1);
    // b*i は64ビットの符号付き範囲外だが、加算後の値は表現できる。
    negative.range_add(2, 4, kLargeStep, 0);
    assert(negative.range_min(2, 4) == 0);
    assert(negative.range_min(3, 4) == kLargeStep);

    const std::array<I, 9> equal_cutoffs{kLow, kHigh, kLow, kHigh};
    RangeLinearAddRangeMin tied(equal_cutoffs);
    tied.range_add(0, 2, kLow, 0);
    tied.range_add(0, 2, -kHigh, 0);
    assert(tied.range_min(0, 1) == kLow && tied.range_min(1, 2) == kLow);
    assert(tied.range_min(0, 2) == kLow);

    // 幅2の辺の負の境界を挟み、最小位置が切り替わることを確認する。
    const std::array<I, 18> fractional_cutoff{-kHigh, 0, kHigh - 1};
    RangeLinearAddRangeMin at_cutoff(fractional_cutoff);
    at_cutoff.range_add(0, 3, -kHigh, kHigh);
    assert(at_cutoff.range_min(0, 3) == -1);
    RangeLinearAddRangeMin above_cutoff(fractional_cutoff);
    above_cutoff.range_add(0, 3, -kHigh + 1, kHigh);
    assert(above_cutoff.range_min(0, 3) == 0);

    std::mt19937_64 rng(6267137);
    for (int trial = 0; trial < 450; ++trial)
    {
        const int n = trial % 133 + 1;
        std::vector<I> values(n);
        for (auto &value : values)
        {
            value = static_cast<I>(rng() % 2001) - 1000;
        }
        RangeLinearAddRangeMin data(values);
        assert(data.size() == n);
        for (int i = 0; i < 240; ++i)
        {
            const auto [left, right] = std::minmax({static_cast<int>(rng() % (n + 1)), static_cast<int>(rng() % (n + 1))});
            if (i % 3 != 0)
            {
                const auto b = static_cast<I>(rng() % 20001) - 10000;
                const auto c = static_cast<I>(rng() % 200001) - 100000;
                data.range_add(left, right, b, c);
                for (int j = left; j < right; ++j)
                {
                    values[j] += b * j + c;
                }
            }
            if (left == right)
            {
                assert(!data.range_min(left, right));
            }
            else
            {
                assert(data.range_min(left, right) == *std::min_element(values.begin() + left, values.begin() + right));
            }
            assert(data.range_min(0, n) == *std::min_element(values.begin(), values.end()));
            const auto k = static_cast<int>(rng() % n);
            assert(data.range_min(k, k + 1) == values[k]);
        }
    }

    // Exercise partial leaves and padding beyond the last real block.
    // Switch to wide arithmetic after some nodes already have narrow tags.
    constexpr int kBlockTestSize = 18437;
    std::vector<I> values(kBlockTestSize);
    for (int i = 0; i < kBlockTestSize; ++i)
    {
        values[i] = (i % 43) * (i % 43) - i % 7;
    }
    RangeLinearAddRangeMin blocks(values);
    const auto check_update = [&](int left, int right, I b, I c)
    {
        blocks.range_add(left, right, b, c);
        for (int i = left; i < right; ++i)
        {
            values[i] += b * i + c;
        }
        assert(blocks.range_min(left, right) == *std::min_element(values.begin() + left, values.begin() + right));
        assert(blocks.range_min(0, kBlockTestSize) == *std::min_element(values.begin(), values.end()));
    };
    check_update(1, 2, -3, 11);
    check_update(3, 16, 2, -7);
    check_update(0, kBlockTestSize, -2, 103);
    check_update(kBlockTestSize - 132, kBlockTestSize, 5, -2013);
    check_update(5, kBlockTestSize - 2, -19, -22);
    check_update(kBlockTestSize - 333, kBlockTestSize, 3, 12);
    check_update(17, 18, 0, I{1} << 49);
    check_update(0, kBlockTestSize, 19, -(I{1} << 53));
    check_update(kBlockTestSize - 4, kBlockTestSize, -11, 100);
    for (int i = 0; i < 220; ++i)
    {
        const auto [left, right] = std::minmax({static_cast<int>(rng() % kBlockTestSize), static_cast<int>(rng() % kBlockTestSize)});
        check_update(left, right + 1, static_cast<I>(rng() % 97) - 50, static_cast<I>(rng() % 47) - 13);
    }

    // Cancel different initial slopes in disjoint parts. Verify both
    // sides of each boundary, then widen the data with a large update.
    constexpr int kTiltPart = 16384;
    constexpr I slopes[]{91, -73, 87, -69};
    std::vector<I> tilted(4 * kTiltPart);
    for (int i = 0; i < 4 * kTiltPart; ++i)
    {
        tilted[i] = i * slopes[i / kTiltPart] + i % 29;
    }
    RangeLinearAddRangeMin tilted_data(tilted);
    for (int part = 0; part < 4; ++part)
    {
        const int begin = part * kTiltPart, end = begin + kTiltPart;
        tilted_data.range_add(begin, end, -slopes[part], 0);
        assert(tilted_data.range_min(begin, end) == 0);
        const auto expected = std::min({(begin + 3) % 29, (begin + 4) % 29, (begin + 5) % 29});
        assert(tilted_data.range_min(begin + 3, begin + 6) == expected);
    }
    assert(tilted_data.range_min(0, 4 * kTiltPart) == 0);
    tilted_data.range_add(0, 4 * kTiltPart, 7, I{1} << 52);
    assert(tilted_data.range_min(0, 4 * kTiltPart) == (I{1} << 52));
    std::array<I, 33> near_limit{};
    for (std::size_t i = 0; i < near_limit.size(); ++i)
    {
        near_limit[i] = static_cast<I>(i) << 40;
    }
    RangeLinearAddRangeMin near_limit_data(near_limit);
    assert(near_limit_data.range_min(1, 18) == (I{1} << 40));

    sirkit::detail::CheckRangeLinearAddRangeMinSize(std::numeric_limits<int>::max());
    try
    {
        sirkit::detail::CheckRangeLinearAddRangeMinSize(static_cast<std::size_t>(std::numeric_limits<int>::max()) + 1);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }

#ifndef SKIP_RUNTIME_CHECKS
    for (const auto &[left, right] : {std::pair{-1, 4}, std::pair{3, 1}, std::pair{0, tied.size() + 1}})
    {
        try
        {
            (void)tied.range_min(left, right);
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
#endif
}
