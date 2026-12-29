// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Target_Sum_Subrectangles.cpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <random>
#include <stdexcept>
#include <vector>

using sirkit::count_subrectangles_with_sum;
using Value = std::int64_t;
using Count = std::uint64_t;

template <typename Error, typename Operation>
void expect_error(Operation operation)
{
    bool rejected = false;
    try
    {
        operation();
    }
    catch (const Error &)
    {
        rejected = true;
    }
    assert(rejected);
}

void boundary_cases()
{
    const auto unused = [](int, int)
    {
        assert(false);
        return 0;
    };
    assert(count_subrectangles_with_sum(0, 100, 0, unused) == 0);
    assert(count_subrectangles_with_sum(100, 0, 10, unused) == 0);

    const auto zero = [](int, int) { return 0; };
    assert(count_subrectangles_with_sum(1, 100000, 0, zero) == 5000050000ULL);
    assert(count_subrectangles_with_sum(100000, 1, 1, zero) == 0);
    for (int width : {65535, 65536, 65537})
    {
        const auto w = static_cast<Count>(width);
        assert(count_subrectangles_with_sum(2, width, 0, zero) == w * (w + 1) / 2 * 3);
    }

    // 幅が配列を使う上限の帯、その直後の帯、全て相殺される帯を混ぜる。
    for (int step : {48, 49})
    {
        const auto alternating = [step](int r, int c) { return (r + c) % 2 ? -step : step; };
        assert(count_subrectangles_with_sum(3, 2, 0, alternating) == 10);
        assert(count_subrectangles_with_sum(3, 2, step, alternating) == 4);
        assert(count_subrectangles_with_sum(3, 2, -step, alternating) == 4);
    }

    constexpr Value low = std::numeric_limits<Value>::min();
    constexpr Value high = std::numeric_limits<Value>::max();
    const auto low_cell = [](int, int)
    {
        return low;
    };
    const auto high_cell = [](int, int)
    {
        return high;
    };
    assert(count_subrectangles_with_sum(1, 1, low, high_cell) == 0);
    assert(count_subrectangles_with_sum(1, 1, high, low_cell) == 0);
    assert(count_subrectangles_with_sum(1, 1, low, low_cell) == 1);
    assert(count_subrectangles_with_sum(1, 1, high, high_cell) == 1);

    const std::array<Value, 3> values{high, low, 1};
    const auto row = [&](int, int col)
    {
        return values[static_cast<std::size_t>(col)];
    };
    assert(count_subrectangles_with_sum(1, 3, 0, row) == 1);
    assert(count_subrectangles_with_sum(1, 3, -1, row) == 1);
    assert(count_subrectangles_with_sum(1, 3, 1, row) == 1);
    assert(count_subrectangles_with_sum(1, 3, low + 1, row) == 1);

    constexpr Count max_count = std::numeric_limits<Count>::max();
    assert(sirkit::detail::AddSubrectangleCount(max_count - 1, 1) == max_count);
    // コピーできない読み取り関数も使える。
    const auto result = count_subrectangles_with_sum(65, 2, 0, [p = std::make_unique<int>(0)](int, int) mutable
    {
        return *p;
    });
    assert(result == 65 * 66 / 2 * 3);
    expect_error<std::runtime_error>([]
    {
        static_cast<void>(count_subrectangles_with_sum(2, 65, 0, [](int r, int c)
        {
            if (r == 1 && c == 37)
            {
                throw std::runtime_error("cannot read");
            }
            return 0;
        }));
    });
#ifndef SKIP_RUNTIME_CHECKS
    expect_error<std::invalid_argument>([&] { static_cast<void>(count_subrectangles_with_sum(-1, 1, 0, unused)); });
    expect_error<std::invalid_argument>([&] { static_cast<void>(count_subrectangles_with_sum(1, -1, 0, unused)); });
    expect_error<std::overflow_error>([]
    {
        static_cast<void>(count_subrectangles_with_sum(1, 2, 0, [](int, int col)
        {
            return col == 0 ? high : 1;
        }));
    });
    expect_error<std::overflow_error>([]
    {
        static_cast<void>(count_subrectangles_with_sum(1, 2, 0, [](int, int col)
        {
            return col == 0 ? low : -1;
        }));
    });
    expect_error<std::overflow_error>([]
    {
        static_cast<void>(sirkit::detail::AddSubrectangleCount(max_count, 1));
    });
    // 2行目を足した時点で縦の和だけがあふれる。各行の累積和は範囲内。
    expect_error<std::overflow_error>([]
    {
        static_cast<void>(count_subrectangles_with_sum(2, 64, 0, [](int r, int c) -> Value
        {
            if (c == 0)
            {
                return r == 0 ? -1 : 0;
            }
            return c == 1 ? (r == 0 ? high : 1) : 0;
        }));
    });
#endif
}

void compare_bands(int h, int w, const std::vector<Value> &grid, Value target)
{
    // 2次元累積和を使い、4辺の全組を調べる。ここでは中間値もint64_tに収まる。
    const auto at = [&](int i, int j) { return grid[static_cast<std::size_t>(i * w + j)]; };
    std::vector<Value> sums(static_cast<std::size_t>((h + 1) * (w + 1)));
    auto prefix = [&](int i, int j) -> Value & { return sums[static_cast<std::size_t>(i * (w + 1) + j)]; };
    for (int i = 0; i < h; ++i)
    {
        for (int j = 0; j < w; ++j)
        {
            prefix(i + 1, j + 1) = prefix(i + 1, j) + prefix(i, j + 1) - prefix(i, j) + at(i, j);
        }
    }
    Count expected = 0;
    for (int i = 0; i < h; ++i)
    {
        for (int k = i + 1; k <= h; ++k)
        {
            for (int j = 0; j < w; ++j)
            {
                for (int l = j + 1; l <= w; ++l)
                {
                    expected += prefix(k, l) - prefix(k, j) - prefix(i, l) + prefix(i, j) == target;
                }
            }
        }
    }
    assert(count_subrectangles_with_sum(h, w, target, at) == expected);
    assert(count_subrectangles_with_sum(w, h, target, [&](int i, int j) { return at(j, i); }) == expected);
}

void wide_bands()
{
    constexpr Value scale = 1000003;
    std::mt19937 random(9141);
    for (int w : {61, 62, 63, 64, 65, 66, 67, 68, 257})
    {
        std::vector<Value> grid(static_cast<std::size_t>(3 * w));
        for (auto &x : grid)
        {
            x = scale * (static_cast<Value>(random() % 5) - 2);
        }
        for (Value t : {-scale, Value{0}, scale})
        {
            compare_bands(3, w, grid, t);
            for (Value direction : {-scale, scale})
            {
                std::vector<Value> row(static_cast<std::size_t>(w), direction);
                compare_bands(1, w, row, t);
                row[8] = row[9] = row[14] = row.back() = 0;
                compare_bands(1, w, row, t);
                row[static_cast<std::size_t>(w - 3)] = -direction;
                compare_bands(1, w, row, t);
            }
        }
    }
    constexpr auto low = std::numeric_limits<Value>::min();
    const auto jump = [](int, int c) -> Value { return c == 41 ? low : 0; };
    assert(count_subrectangles_with_sum(1, 80, low, jump) == 42 * 39);
    assert(count_subrectangles_with_sum(1, 80, 0, jump) == 41 * 42 / 2 + 38 * 39 / 2);
}

void concentrated_collisions()
{
    // 乗数を1に固定して先頭のキーを一つのバケットに集める。
    // 比較回数の上限を超える前後と、最後に極値が現れる場合を調べる。
    sirkit::detail::SubrectanglePrefixCounts counts;
    constexpr auto low = std::numeric_limits<Value>::min(), high = std::numeric_limits<Value>::max();
    for (int size : {10, 12, 13, 14, 15, 16, 17, 257})
    {
        std::vector<Value> prefixes;
        for (int i = 0; i < size; ++i)
        {
            prefixes.push_back((i * 29 % 127) * 4097);
        }
        if (size > 100)
        {
            prefixes.insert(prefixes.end(), {low, low, high, high, 0, 0});
        }
        for (Value t : std::array<Value, 7>{0, 4097, -4097, low, high, -1, 1})
        {
            Count expected = 0;
            for (std::size_t i = 0; i < prefixes.size(); ++i)
            {
                const auto x = prefixes[i];
                if ((t > 0 && x > high - t) || (t < 0 && x < low - t))
                {
                    continue;
                }
                for (auto j = i + 1; j < prefixes.size(); ++j)
                {
                    expected += prefixes[j] == x + t;
                }
            }
            assert(counts.Sparse(prefixes, t, 1) == expected);
        }
    }
}

void random_matrices()
{
    std::mt19937 random(0xab7410);
    for (int test = 0; test < 1800; ++test)
    {
        const int h = static_cast<int>(random() % 7);
        const int w = static_cast<int>(random() % 7);
        const Value target = static_cast<Value>(random() % 29) - 14;
        std::vector<Value> grid(static_cast<std::size_t>(h * w));
        for (auto &value : grid)
        {
            value = static_cast<Value>(random() % 15) - 7;
        }
        const auto at = [&](int row, int col)
        {
            assert(0 <= row && row < h && 0 <= col && col < w);
            return grid[static_cast<std::size_t>(row * w + col)];
        };

        Count expected = 0;
        for (int top = 0; top < h; ++top)
        {
            for (int bottom = top + 1; bottom <= h; ++bottom)
            {
                for (int left = 0; left < w; ++left)
                {
                    for (int right = left + 1; right <= w; ++right)
                    {
                        Value sum = 0;
                        for (int row = top; row < bottom; ++row)
                        {
                            for (int col = left; col < right; ++col)
                            {
                                sum += at(row, col);
                            }
                        }
                        expected += sum == target;
                    }
                }
            }
        }
        assert(count_subrectangles_with_sum(h, w, target, at) == expected);
    }
}

int main()
{
    boundary_cases();
    random_matrices();
    wide_bands();
    concentrated_collisions();
}
