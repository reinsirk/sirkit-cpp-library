// SPDX-License-Identifier: CC0-1.0
#include "Geometry/L1_Origin_Line_Fit.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Point = std::pair<std::int32_t, std::int32_t>;
using sirkit::Fraction;

Fraction cost_at(const std::vector<Point> &points, Fraction slope, bool swapped)
{
    Fraction total;
    for (const auto &[x, y] : points)
    {
        total += (Fraction(swapped ? y : x) * slope - Fraction(swapped ? x : y)).abs();
    }
    return total;
}

Fraction brute(const std::vector<Point> &points)
{
    auto best = cost_at(points, Fraction(0), false);
    for (const bool swapped : {false, true})
    {
        for (const auto slope : {Fraction(-1), Fraction(0), Fraction(1)})
        {
            best = std::min(best, cost_at(points, slope, swapped));
        }
        for (const auto &[x, y] : points)
        {
            const auto a = swapped ? y : x, b = swapped ? x : y;
            if (a)
            {
                const Fraction slope(b, a);
                if (slope.abs() <= 1)
                {
                    best = std::min(best, cost_at(points, slope, swapped));
                }
            }
        }
    }
    return best;
}

// 比を厳密に整列し、ちょうど半分なら小さい方の傾きを選ぶ。
Fraction sorted_slope(const std::vector<Point> &points, bool swapped)
{
    std::vector<std::pair<Fraction, std::int64_t>> ordered;
    std::int64_t total = 0;
    for (const auto &[x, y] : points)
    {
        const std::int64_t a = swapped ? y : x, b = swapped ? x : y;
        if (a != 0)
        {
            const auto weight = a < 0 ? -a : a;
            ordered.emplace_back(std::clamp(Fraction(b, a), Fraction(-1), Fraction(1)), weight);
            total += weight;
        }
    }
    std::ranges::sort(ordered);
    std::int64_t sum = 0;
    for (const auto &[slope, weight] : ordered)
    {
        sum += weight;
        if (2 * sum >= total)
        {
            return slope;
        }
    }
    return 0;
}

void verify_sorted(const std::vector<Point> &points)
{
    const auto a = sorted_slope(points, false), b = sorted_slope(points, true);
    const auto horizontal = cost_at(points, a, false), vertical = cost_at(points, b, true);
    const auto result = sirkit::l1_origin_line_fit(points);
    assert(result.swapped == (vertical < horizontal));
    assert(result.cost == std::min(horizontal, vertical));
    assert(result.slope == (result.swapped ? b : a));
}

void test_pivot_order()
{
    // 等間隔で調べる位置だけに小さい値を置き、中央値を再帰的に選ぶ経路を通す。
    for (const int n : {166, 266, 2048, 8193})
    {
        std::vector<int> indices(n);
        std::iota(indices.begin(), indices.end(), 0);
        std::vector<Point> points(n);
        int y = 1;
        for (int step = 0; step < 4; ++step)
        {
            const int k = static_cast<int>(indices.size()), d = k / 8;
            for (const int i : {0, d, 2 * d, 3 * d, k / 2, 5 * d, 6 * d, 7 * d, k - 1})
            {
                points[indices[i]] = {n, y};
            }
            ++y;
            std::erase_if(indices, [&](int i) { return points[i].first != 0; });
        }
        for (const int i : indices)
        {
            points[i] = {n, y++};
        }
        verify_sorted(points);
        for (auto &point : points)
        {
            point.second = -point.second;
        }
        verify_sorted(points);
    }
}

void test_weighted_selection()
{
    std::mt19937 rng(198021);
    for (int trial = 0; trial < 160; ++trial)
    {
        const int bound = trial % 3 == 0 ? 5 : 1000000;
        std::vector<Point> points(24 + rng() % 700);
        for (auto &[x, y] : points)
        {
            x = static_cast<int>(rng() % (2 * bound + 1)) - bound;
            y = static_cast<int>(rng() % (2 * bound + 1)) - bound;
        }
        verify_sorted(points);
    }
    verify_sorted({{0, 0}, {0, 0}});
    verify_sorted({{2, -2}, {2, 2}});
    verify_sorted({{1, -1}, {2, -1}, {3, 1}});
    verify_sorted({{INT32_MIN, INT32_MAX}});
    verify_sorted({{INT32_MAX, INT32_MIN}});
    verify_sorted({{INT32_MIN, INT32_MIN}});
    verify_sorted({{INT32_MIN, 1}, {INT32_MIN, -1}});
    verify_sorted(std::vector<Point>(1000, {INT32_MIN, INT32_MAX}));
}
}

int main()
{
    test_weighted_selection();
    test_pivot_order();
    using sirkit::l1_origin_line_fit;
    const auto empty = l1_origin_line_fit({});
    assert(empty.cost == 0 && empty.slope == 0 && !empty.swapped);
    const auto vertical = l1_origin_line_fit(std::array<Point, 2>{{{0, 3}, {0, -4}}});
    assert(vertical.cost == 0 && vertical.slope == 0 && vertical.swapped);
    const auto horizontal = l1_origin_line_fit(std::array<Point, 3>{{{4, 3}, {1, 1}, {-8, -6}}});
    assert(horizontal.cost == Fraction(1, 4) && horizontal.slope == Fraction(3, 4) && !horizontal.swapped);

    std::mt19937 rng(5164);
    for (int trial = 0; trial < 1800; ++trial)
    {
        std::vector<Point> points(rng() % 14);
        for (auto &[x, y] : points)
        {
            x = static_cast<int>(rng() % 19) - 9;
            y = static_cast<int>(rng() % 19) - 9;
        }
        const auto result = l1_origin_line_fit(points);
        assert(result.slope.abs() <= 1);
        assert(cost_at(points, result.slope, result.swapped) == result.cost);
        assert(result.cost == brute(points));
    }

    constexpr auto kLo = std::numeric_limits<std::int32_t>::min();
    constexpr auto kHi = std::numeric_limits<std::int32_t>::max();
    const auto extreme = l1_origin_line_fit(std::array<Point, 2>{{{kLo, kLo}, {kLo, kHi}}});
    assert(extreme.cost == INT64_C(4294967295));
    std::vector<Point> overflow(6, {kHi, 1});
    overflow.insert(overflow.end(), 3, {1, kHi});
    overflow.emplace_back(0, kHi);
    try
    {
        (void)l1_origin_line_fit(overflow);
        assert(false);
    }
    catch (const std::overflow_error &)
    {
    }
#ifndef SKIP_RUNTIME_CHECKS
    try
    {
        sirkit::detail::CheckOriginFitSize(static_cast<std::size_t>(std::numeric_limits<int>::max()) + 1);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
#endif
}
