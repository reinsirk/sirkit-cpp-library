// SPDX-License-Identifier: CC0-1.0
#include "Geometry/Trapezoid_Count.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <random>
#include <set>
#include <span>
#include <stdexcept>
#include <vector>

namespace
{
using sirkit::TrapezoidCounts;
using sirkit::TrapezoidPoint;

auto edges(const auto &points, std::size_t a, std::size_t b)
{
    return std::pair(static_cast<std::int64_t>(points[b].first) - points[a].first,
                     static_cast<std::int64_t>(points[b].second) - points[a].second);
}

int cross(auto a, auto b)
{
    // 積の差は64ビットを超え得るので、符号と絶対値を別々に比べる。
    const auto product = [](std::int64_t x, std::int64_t y)
    {
        const auto magnitude = static_cast<std::uint64_t>(std::abs(x)) * static_cast<std::uint64_t>(std::abs(y));
        return std::pair(magnitude != 0 && (x < 0) != (y < 0), magnitude);
    };
    const auto [negative_p, p] = product(a.first, b.second);
    const auto [negative_q, q] = product(a.second, b.first);
    if (negative_p != negative_q)
    {
        return negative_p ? -1 : 1;
    }
    const int sign = (p > q) - (p < q);
    return negative_p ? -sign : sign;
}

TrapezoidCounts brute(std::span<const TrapezoidPoint> p)
{
    TrapezoidCounts count{};
    for (std::size_t i = 0; i < p.size(); ++i)
    {
        for (std::size_t j = i + 1; j < p.size(); ++j)
        {
            for (std::size_t k = j + 1; k < p.size(); ++k)
            {
                for (std::size_t l = k + 1; l < p.size(); ++l)
                {
                    std::array order{i, j, k, l};
                    do
                    {
                        const auto a = edges(p, order[0], order[1]), b = edges(p, order[1], order[2]);
                        const auto c = edges(p, order[2], order[3]), d = edges(p, order[3], order[0]);
                        if (cross(a, b) <= 0 || cross(b, c) <= 0 || cross(c, d) <= 0 || cross(d, a) <= 0)
                        {
                            continue;
                        }
                        const bool first = cross(a, c) == 0, second = cross(b, d) == 0;
                        count.trapezoids += first || second;
                        count.parallelograms += first && second;
                        break;
                    } while (std::next_permutation(order.begin() + 1, order.end()));
                }
            }
        }
    }
    return count;
}

void check(std::span<const TrapezoidPoint> points)
{
    const auto actual = sirkit::count_trapezoids(points), expected = brute(points);
    assert(actual.trapezoids == expected.trapezoids && actual.parallelograms == expected.parallelograms);
}
}

int main()
{
    using sirkit::count_trapezoids;
    assert(count_trapezoids({}).trapezoids == 0);
    const std::array<TrapezoidPoint, 5> on_line{{{0, -3}, {0, -1}, {0, 0}, {0, 1}, {0, 3}}};
    const auto degenerate = count_trapezoids(on_line);
    assert(degenerate.trapezoids == 0 && degenerate.parallelograms == 0);
    constexpr auto high = std::numeric_limits<std::int32_t>::max();
    constexpr auto low = std::numeric_limits<std::int32_t>::min();
    const std::array<TrapezoidPoint, 4> box{{{low, low}, {high, low}, {high, high}, {low, high}}};
    const auto extreme = count_trapezoids(box);
    assert(extreme.trapezoids == 1 && extreme.parallelograms == 1);
    check(std::array<TrapezoidPoint, 8>{{{low, low}, {low, high}, {high, low}, {high, high},
                                         {low + 1, low}, {high, high - 1}, {low + 1, high}, {high, low + 1}}});

    // (52,5) と (54,23) は同じ分類用キーになる。単独の線分、共線、平行四辺形を含める。
    check(std::array<TrapezoidPoint, 4>{{{0, 0}, {52, 5}, {54, 23}, {0, 11}}});
    check(std::array<TrapezoidPoint, 4>{{{0, 0}, {52, 5}, {54, 23}, {104, 10}}});
    check(std::array<TrapezoidPoint, 4>{{{0, 0}, {52, 5}, {54, 23}, {106, 28}}});

    std::mt19937 random(418);
    for (int test = 0; test < 1600; ++test)
    {
        const std::size_t n = random() % 11;
        std::set<TrapezoidPoint> set;
        while (set.size() < n)
        {
            set.emplace(static_cast<int>(random() % 9) - 4, static_cast<int>(random() % 9) - 4);
        }
        std::vector<TrapezoidPoint> points(set.begin(), set.end());
        std::shuffle(points.begin(), points.end(), random);
        check(points);
    }
    for (int test = 0; test < 300; ++test)
    {
        constexpr std::array coordinates{low, low + 1, -2, 0, 1, high - 1, high};
        std::set<TrapezoidPoint> distinct;
        while (distinct.size() < 9)
        {
            const auto x = coordinates[random() % coordinates.size()];
            const auto y = coordinates[random() % coordinates.size()];
            distinct.emplace(x, y);
        }
        std::vector<TrapezoidPoint> points(distinct.begin(), distinct.end());
        std::shuffle(points.begin(), points.end(), random);
        check(points);
    }

    // 45点では990本、46点では1,035本。整列方法が変わる前後でも総当たりと照合する。
    for (int n : {45, 46, 47})
    {
        std::vector<TrapezoidPoint> points;
        for (int i = 0; i < n; ++i)
        {
            const auto x = i % 7, y = i / 7;
            points.emplace_back(52 * x + 54 * y, 5 * x + 23 * y);
        }
        std::shuffle(points.begin(), points.end(), random);
        check(points);
    }
    {
        // 2行から各2点を取ると台形になる。同じ長さの底辺を選ぶと平行四辺形になる。
        constexpr std::uint64_t m = 400;
        std::vector<TrapezoidPoint> points;
        for (int i = 0; i < static_cast<int>(m); ++i)
        {
            points.emplace_back(low + i, 0);
            points.emplace_back(high - i, 1);
        }
        const auto counts = count_trapezoids(points);
        const auto ways = m * (m - 1) / 2;
        assert(counts.trapezoids == ways * ways && counts.parallelograms == m * (m - 1) * (2 * m - 1) / 6);
    }
    {
        std::vector<TrapezoidPoint> points;
        for (int i = 0; i < 92682; ++i)
        {
            points.emplace_back(i, -i);
        }
        const auto counts = count_trapezoids(points);
        assert(counts.trapezoids == 0 && counts.parallelograms == 0);
    }
#ifndef SKIP_RUNTIME_CHECKS
    try
    {
        (void)count_trapezoids(std::array<TrapezoidPoint, 2>{{{0, 0}, {0, 0}}});
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
    try
    {
        (void)count_trapezoids(std::vector<TrapezoidPoint>(92683));
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
#endif
}
