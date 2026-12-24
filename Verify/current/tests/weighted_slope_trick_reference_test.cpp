// SPDX-License-Identifier: CC0-1.0
#include "DataStructure/Weighted_Slope_Trick.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
template <class Exception, class Function>
void expect_throw(Function function)
{
    try
    {
        function();
        assert(false);
    }
    catch (const Exception &)
    {
    }
}

void check_transfers()
{
    using sirkit::WeightedSlopeTrick;
    std::mt19937 rng(10801);
    for (int sign : {-1, 1})
    {
        for (bool shuffled : {false, true})
        {
            for (int count : {0, 12, 64, 260})
            {
                WeightedSlopeTrick cost;
                std::vector<int> from, to;
                for (int i = 0; i < 64; ++i)
                {
                    from.push_back(i + 3);
                }
                for (int i = 0; i < count; ++i)
                {
                    to.push_back(i + 100);
                }
                if (shuffled)
                {
                    std::shuffle(from.begin(), from.end(), rng);
                    std::shuffle(to.begin(), to.end(), rng);
                }
                for (int p : from)
                {
                    if (sign > 0)
                    {
                        cost.add_left_hinge(p, 2);
                    }
                    else
                    {
                        cost.add_right_hinge(-p, 2);
                    }
                }
                for (int p : to)
                {
                    if (sign > 0)
                    {
                        cost.add_right_hinge(p);
                    }
                    else
                    {
                        cost.add_left_hinge(-p);
                    }
                }
                cost.shift(-2, 1);
                const auto before = cost.prepare_eval();
                for (int weight : {1, 2, 3, 19, 127, 128, 129})
                {
                    auto changed = cost;
                    if (sign > 0)
                    {
                        changed.add_right_hinge(0, weight);
                    }
                    else
                    {
                        changed.add_left_hinge(0, weight);
                    }
                    const auto index = changed.prepare_eval();
                    for (int t = -5; t <= 360; ++t)
                    {
                        const int x = t * sign;
                        int expected = 0;
                        for (int p : from)
                        {
                            expected += 2 * std::max(p - (sign > 0 ? 2 : 1) - t, 0);
                        }
                        for (int p : to)
                        {
                            expected += std::max(t - p - (sign > 0 ? 1 : 2), 0);
                        }
                        assert(before.eval(x) == expected);
                        expected += weight * std::max(t, 0);
                        assert(changed.eval(x) == expected && index.eval(x) == expected);
                    }
                }
            }
        }
    }
}

void check_index()
{
    using sirkit::WeightedSlopeTrick;
    constexpr auto kLo = std::numeric_limits<std::int64_t>::min();
    constexpr auto kHi = std::numeric_limits<std::int64_t>::max();
    std::mt19937 rng(131745);
    for (int n : {255, 256, 257, 1025})
    {
        std::vector<int> points;
        for (int i = 0; i < n; ++i)
        {
            points.push_back(i + 1);
        }
        std::shuffle(points.begin(), points.end(), rng);
        WeightedSlopeTrick f;
        for (int p : points)
        {
            f.add_left_hinge(-p, p);
            f.add_right_hinge(p, p);
        }
        const auto old = f.prepare_eval();
        auto snapshot = old;
        f.add_constant(7);
        snapshot = f.prepare_eval();
        for (int j = 0; j <= n + 1; ++j)
        {
            const auto expected = std::int64_t(j - 1) * j * (j + 1) / 6;
            assert(old.eval(j) == expected && old.eval(-j) == expected);
            assert(f.eval(j) == expected + 7 && f.eval(-j) == expected + 7);
            assert(snapshot.eval(j) == expected + 7 && snapshot.eval(-j) == expected + 7);
        }
        f.clear_left();
        f.add_right_hinge(kLo);
        f.add_right_hinge(kHi);
        auto wide = f.prepare_eval();
        assert(wide.eval(kLo + 2) == 9);
        expect_throw<std::overflow_error>([&] { (void)wide.eval(kHi); });
    }

    WeightedSlopeTrick sparse;
    int expected = 0;
    for (int i = 1; i <= 4096; ++i)
    {
        const int p = (i & (i - 1)) == 0 ? 10000 - i : -i;
        sparse.add_left_hinge(p);
        expected += std::max(p, 0);
    }
    assert(sparse.eval(0) == expected);
    assert(sparse.prepare_eval().eval(0) == expected);

    WeightedSlopeTrick truncated;
    truncated.add_left_hinge(0, std::numeric_limits<std::uint64_t>::max());
    truncated.add_left_hinge(-1, 1);
    auto prefix = truncated.prepare_eval();
    assert(prefix.eval(0) == 0);
    expect_throw<std::overflow_error>([&] { (void)prefix.eval(-1); });
}

void check_sums()
{
    using sirkit::WeightedSlopeTrick;
    using I = std::int64_t;
    constexpr I kHi = std::numeric_limits<I>::max();
    constexpr I kWide = (I{1} << 32) + 17;
    std::mt19937 rng(923913);
    for (int n : {15, 16, 17, 31, 32, 33, 63, 64, 65, 259, 513})
    {
        std::vector<int> points;
        for (int i = 1; i <= n; ++i)
        {
            points.push_back(i);
        }
        for (bool shuffled : {false, true})
        {
            if (shuffled)
            {
                std::shuffle(points.begin(), points.end(), rng);
            }
            for (int shape : {0, 1, 2})
            {
                const I scale = shape == 1 ? kWide : 1;
                const I weight = shape == 2 ? kWide : 1;
                WeightedSlopeTrick f;
                for (int p : points)
                {
                    f.add_left_hinge(p * scale, weight);
                }
                f.shift(-7);
                for (int x : {-1, 0, 1, n / 2, n - 1, n, n + 1})
                {
                    I sum = 0;
                    for (int p : points)
                    {
                        sum += std::max(p - x, 0) * scale * weight;
                    }
                    assert(f.eval(x * scale - 7) == sum);
                }
            }
        }
    }
    WeightedSlopeTrick near_limit;
    near_limit.add_constant(kHi - 20);
    near_limit.add_left_hinge(0);
    near_limit.add_left_hinge(7);
    near_limit.add_left_hinge(-2);
    assert(near_limit.eval(0) == kHi - 13);
    assert(near_limit.eval(-3) == kHi - 6);
    expect_throw<std::overflow_error>([&] { (void)near_limit.eval(-10); });
}
}

int main()
{
    using sirkit::WeightedSlopeTrick;
    check_transfers();
    check_index();
    check_sums();
    constexpr int kRadius = 256;
    std::mt19937 rng(187551);
    for (int round = 0; round < 300; ++round)
    {
        std::array<std::int64_t, 2 * kRadius + 1> values{};
        WeightedSlopeTrick model;
        for (int step = 0; step < 24; ++step)
        {
            const int center = static_cast<int>(rng() % 31) - 15;
            const int weight = static_cast<int>(rng() % 20);
            const int type = static_cast<int>(rng() % 8);
            if (type <= 2)
            {
                if (type == 0)
                {
                    model.add_left_hinge(center, weight);
                }
                else if (type == 1)
                {
                    model.add_right_hinge(center, weight);
                }
                else
                {
                    model.add_abs(center, weight);
                }
                for (int x = -kRadius; x <= kRadius; ++x)
                {
                    const int rise = type == 0   ? std::max(center - x, 0)
                                     : type == 1 ? std::max(x - center, 0)
                                                 : std::abs(x - center);
                    values[x + kRadius] += static_cast<std::int64_t>(weight) * rise;
                }
            }
            else if (type == 3)
            {
                model.add_constant(center);
                for (auto &v : values)
                {
                    v += center;
                }
            }
            else if (type == 4 || type == 5)
            {
                const int lo = static_cast<int>(rng() % 5) - 2;
                const int hi = type == 4 ? lo : lo + static_cast<int>(rng() % 5);
                if (type == 4)
                {
                    model.shift(lo);
                }
                else
                {
                    model.shift(lo, hi);
                }
                const auto old = values;
                for (int j = 0; j <= 2 * kRadius; ++j)
                {
                    const int first = std::clamp(j - hi, 0, 2 * kRadius);
                    const int last = std::clamp(j - lo, 0, 2 * kRadius);
                    values[j] = *std::min_element(old.begin() + first, old.begin() + last + 1);
                }
            }
            else if (type == 6)
            {
                model.clear_left();
                for (int j = 2 * kRadius - 1; j >= 0; --j)
                {
                    values[j] = std::min(values[j], values[j + 1]);
                }
            }
            else
            {
                model.clear_right();
                for (int j = 1; j <= 2 * kRadius; ++j)
                {
                    values[j] = std::min(values[j], values[j - 1]);
                }
            }
            const auto smallest = *std::min_element(values.begin(), values.end());
            assert(model.min_value() == smallest);
            const auto best = model.argmin();
            const auto snapshot = model.prepare_eval();
            for (int x = -30; x <= 30; ++x)
            {
                assert(model.eval(x) == values[x + kRadius]);
                assert(snapshot.eval(x) == values[x + kRadius]);
                assert(((!best.lower || x >= *best.lower) && (!best.upper || x <= *best.upper)) ==
                       (model.eval(x) == smallest));
            }
        }
    }

    constexpr auto kLo = std::numeric_limits<std::int64_t>::min();
    constexpr auto kHi = std::numeric_limits<std::int64_t>::max();
    WeightedSlopeTrick large;
    large.add_constant(kLo);
    expect_throw<std::overflow_error>([&]
                                      {
                                          large.add_constant(-1);
                                      });
    large.add_left_hinge(kHi);
    assert(large.eval(kLo) == kHi);
    large.add_right_hinge(kLo);
    assert(large.min_value() == kHi);
    assert(large.argmin().lower == kLo && large.argmin().upper == kHi);
    expect_throw<std::overflow_error>([&]
                                      {
                                          large.add_constant(1);
                                      });
    expect_throw<std::overflow_error>([&]
                                      {
                                          large.shift(1);
                                      });
    assert(large.argmin().lower == kLo && large.argmin().upper == kHi);
    expect_throw<std::overflow_error>([&]
                                      {
                                          large.shift(-1);
                                      });
#ifndef SKIP_RUNTIME_CHECKS
    expect_throw<std::invalid_argument>([&]
                                        {
                                            large.shift(1, -1);
                                        });
#endif

    WeightedSlopeTrick overflow;
    overflow.add_left_hinge(kHi, 2);
    expect_throw<std::overflow_error>([&]
                                      {
                                          overflow.add_right_hinge(kLo);
                                      });
    expect_throw<std::overflow_error>([&]
                                      {
                                          (void)overflow.eval(kLo);
                                      });
    assert(overflow.argmin().lower == kHi && !overflow.argmin().upper);
    WeightedSlopeTrick key_low;
    key_low.add_abs(kLo);
    key_low.shift(1);
    expect_throw<std::overflow_error>([&]
                                      {
                                          key_low.add_abs(kLo);
                                      });
    assert(key_low.argmin().lower == kLo + 1 && key_low.min_value() == 0);
    WeightedSlopeTrick key_high;
    key_high.add_abs(kHi);
    key_high.shift(-1);
    expect_throw<std::overflow_error>([&]
                                      {
                                          key_high.add_abs(kHi);
                                      });
    assert(key_high.argmin().upper == kHi - 1 && key_high.min_value() == 0);

    WeightedSlopeTrick offset;
    offset.add_left_hinge(-kHi);
    offset.shift(kHi);
    expect_throw<std::overflow_error>([&] { offset.shift(1); });
    assert(offset.argmin().lower == 0);
    offset.clear_left();
    offset.add_left_hinge(kLo);
    assert(offset.argmin().lower == kLo);
    for (int n : {4, 16})
    {
        WeightedSlopeTrick key_error;
        key_error.add_right_hinge(0);
        key_error.shift(5);
        for (int i = 0; i < n; ++i)
        {
            key_error.add_left_hinge(kLo + 3 + i);
        }
        expect_throw<std::overflow_error>([&] { key_error.add_right_hinge(kLo, n); });
        assert(key_error.eval(kLo) == n * (n + 5) / 2 && key_error.argmin().upper == 5);
    }

    WeightedSlopeTrick rolling_back;
    for (int x = 0; x < 12; ++x)
    {
        rolling_back.add_left_hinge(x);
    }
    rolling_back.add_constant(kHi - 55);
    expect_throw<std::overflow_error>([&]
                                      {
                                          rolling_back.add_right_hinge(0, 12);
                                      });
    assert(rolling_back.argmin().lower == 11 && !rolling_back.argmin().upper);
    assert(rolling_back.eval(10) == kHi - 54 && rolling_back.eval(20) == kHi - 55);
    rolling_back.add_left_hinge(-1);
    expect_throw<std::overflow_error>([&] { rolling_back.add_right_hinge(0, 12); });
    assert(rolling_back.eval(10) == kHi - 54 && rolling_back.eval(20) == kHi - 55);

    constexpr auto kAll = std::numeric_limits<std::uint64_t>::max();
    WeightedSlopeTrick repeated;
    repeated.add_constant(kLo);
    repeated.add_abs(1, kAll);
    auto partial = repeated;
    partial.add_abs(0, kAll - 1);
    assert(partial.eval(0) == kHi && partial.eval(1) == kHi - 1);
    auto original = repeated.prepare_eval();
    assert(original.eval(0) == kHi && original.eval(2) == kHi);
    repeated.add_abs(1);
    auto indexed = repeated.prepare_eval();
    assert(indexed.eval(1) == kLo);
    expect_throw<std::overflow_error>([&] { (void)indexed.eval(0); });
    expect_throw<std::overflow_error>([&] { (void)indexed.eval(2); });
    repeated.add_abs(0, kAll - 1);
    assert(repeated.eval(1) == kHi - 1);
    expect_throw<std::overflow_error>([&] { (void)repeated.eval(0); });
    assert(original.eval(0) == kHi);

    WeightedSlopeTrick saturated;
    saturated.add_constant(kLo);
    saturated.add_left_hinge(1, kAll - 1);
    saturated.add_left_hinge(1, 2);
    saturated.add_right_hinge(0, kAll);
    assert(saturated.min_value() == kHi && saturated.eval(1) == kHi);

    WeightedSlopeTrick two;
    for (int x : {4, 3, 2, 1})
    {
        two.add_left_hinge(x);
    }
    two.add_right_hinge(2, 2);
    two.add_right_hinge(1, 4);
    assert(two.eval(1) == 6 && two.eval(2) == 7);
    WeightedSlopeTrick second;
    for (int x : {6, 3, 2, 1, 0, 5})
    {
        second.add_left_hinge(x);
    }
    second.add_right_hinge(4, 3);
    assert(second.min_value() == 3 && second.eval(4) == 3);

    for (int n : {1, 2, 16})
    {
        WeightedSlopeTrick split;
        for (int x = 1; x <= n; ++x)
        {
            split.add_left_hinge(x);
        }
        auto inside = split;
        inside.add_right_hinge(n / 2, n);
        const int moved_count = n - n / 2;
        assert(inside.min_value() == moved_count * (moved_count + 1) / 2);
        split.add_abs(0, kAll);
        assert(split.eval(0) == n * (n + 1) / 2);
        expect_throw<std::overflow_error>([&] { (void)split.eval(-1); });
    }
    WeightedSlopeTrick outside;
    outside.add_left_hinge(kLo);
    outside.add_left_hinge(0);
    expect_throw<std::overflow_error>([&]
                                      {
                                          outside.shift(-1);
                                      });
    assert(outside.argmin().lower == 0);

    WeightedSlopeTrick flags;
    flags.add_abs(2, 10);
    auto duplicate = flags;
    duplicate.add_left_hinge(3, 1);
    assert(flags.eval(2) == 0 && duplicate.eval(2) == 1);
    auto moved = std::move(duplicate);
    assert(duplicate.eval(2) == 0 && moved.eval(2) == 1);
    moved = flags;
    assert(moved.eval(2) == 0);
    duplicate = std::move(flags);
    assert(flags.eval(4) == 0 && duplicate.eval(4) == 20);
}
