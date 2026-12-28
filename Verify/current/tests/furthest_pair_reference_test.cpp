// SPDX-License-Identifier: CC0-1.0
#include "../../../Geometry/Furthest_Pair.cpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Point = std::pair<std::int32_t, std::int32_t>;

std::optional<std::uint64_t> distance_squared(Point a, Point b)
{
    const auto dx = static_cast<std::uint64_t>(std::max<std::int64_t>(a.first, b.first) -
                                               std::min<std::int64_t>(a.first, b.first));
    const auto dy = static_cast<std::uint64_t>(std::max<std::int64_t>(a.second, b.second) -
                                               std::min<std::int64_t>(a.second, b.second));
    if (std::numeric_limits<std::uint64_t>::max() - dx * dx < dy * dy)
    {
        return std::nullopt;
    }
    return dx * dx + dy * dy;
}

void compare(const std::vector<Point> &points)
{
    const auto original = points;
    std::uint64_t best = 0;
    bool overflow = false;
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        for (std::size_t j = 0; j < i; ++j)
        {
            const auto value = distance_squared(points[i], points[j]);
            overflow |= !value;
            best = std::max(best, value.value_or(0));
        }
    }
    try
    {
        const auto answer = sirkit::furthest_pair(points);
        assert(!overflow);
        assert(answer.has_value() == (points.size() >= 2));
        if (answer)
        {
            assert(answer->first_index < answer->second_index && answer->second_index < points.size());
            assert(answer->distance_squared == best);
            assert(distance_squared(points[answer->first_index], points[answer->second_index]) == best);
        }
    }
    catch (const std::overflow_error &)
    {
        assert(overflow);
    }
    assert(points == original);
}

void check_circle()
{
    // 平行な対辺の多い円周上の格子点。全ての対蹠点が同じ直径を与える。
    std::vector<Point> circle;
    constexpr int radius = 5 * 13 * 17;
    int y = radius;
    for (int x = 0; x < radius; ++x)
    {
        while (x * x + y * y > radius * radius)
        {
            --y;
        }
        if (x * x + y * y == radius * radius)
        {
            circle.insert(circle.end(), {{x, y}, {-y, x}, {-x, -y}, {y, -x}});
        }
    }
    assert(circle.size() == 108);
    compare(circle);
    std::ranges::shuffle(circle, std::mt19937(6721));
    compare(circle);
    circle.emplace_back(1, radius);
    compare(circle);
}

} // namespace

int main()
{
    compare({});
    compare({{0, 0}});
    compare({{0, 0}, {0, 0}});
    compare({{1, 0}, {1, 0}, {1, 0}, {1, 0}});
    compare({{3, 3}, {1, 1}, {2, 2}, {1, 1}, {0, 0}});
    compare({{0, 0}, {0, 9}, {12, 9}, {12, 0}, {0, 0}, {5, 6}});

    // 3×3の格子の全部分集合を照合し、平行な辺を持つ凸包も調べる。
    for (unsigned mask = 0; mask < (1U << 9); ++mask)
    {
        std::vector<Point> points;
        for (int i = 0; i < 9; ++i)
        {
            if (mask & (1U << i))
            {
                points.emplace_back(i / 3 - 1, i % 3 - 1);
            }
        }
        compare(points);
        std::ranges::reverse(points);
        compare(points);
    }

    check_circle();
    std::mt19937 random(3924);
    for (int trial = 0; trial < 4000; ++trial)
    {
        std::vector<Point> points(random() % 50);
        for (auto &[x, y] : points)
        {
            x = static_cast<std::int32_t>(random() % 49) - 24;
            y = static_cast<std::int32_t>(random() % 49) - 24;
        }
        compare(points);
    }

    constexpr auto kLow = std::numeric_limits<std::int32_t>::min();
    constexpr auto kHigh = std::numeric_limits<std::int32_t>::max();
    // 2^32-1 の二乗に足しても収まる整数の二乗は 92681^2 まで。
    for (const int n : {2, 3, 16, 17, 33})
    {
        std::vector<Point> points(n, Point{kLow, 0});
        compare(points);
        points.back() = {kHigh, 92681};
        compare(points);
        points.back().second++;
        compare(points);
    }

    // 外接矩形の対角線は範囲外でも、ひし形の実際の直径は収まる。
    const std::array<Point, 8> large{{{kLow, 0}, {kHigh, 0}, {0, kLow}, {0, kHigh},
                                       {-1, -1}, {1, 1}, {kLow + 1, 3}, {3, kHigh - 1}}};
    for (int trial = 0; trial < 500; ++trial)
    {
        std::vector<Point> points(13 + random() % 50);
        for (auto &p : points)
        {
            p = large[random() % large.size()];
        }
        compare(points);
        for (auto &[x, y] : points)
        {
            x = static_cast<std::int32_t>(random());
            y = static_cast<std::int32_t>(random());
        }
        compare(points);
    }

    // 両端に同じ点列が続いても途中の外れ値と元の添字を見失わない。
    for (const int period : {1, 2, 4, 255, 256, 257})
    {
        std::vector<Point> points;
        for (int i = 0; i < 5 * period + 33; ++i)
        {
            points.emplace_back(i % period, -(i % period));
        }
        compare(points);
        points[points.size() / 2] = {-1000, -50};
        compare(points);
    }

    // 上下の点だけが候補から外れ、残る多数の候補をまとめると左右の2点になる。
    std::vector<Point> repeats{{0, 20}};
    for (int i = 0; i < 150; ++i)
    {
        repeats.emplace_back(i % 2 == 0 ? -100 : 100, 0);
    }
    repeats.emplace_back(0, -20);
    compare(repeats);

    // 四隅のいずれかまでの距離が大きい点を残し、基数ソートへの切り替えをまたぐ。
    for (const int n : {31, 32, 33, 63, 64, 65, 1025})
    {
        std::vector<Point> points;
        for (int i = 0; i < n; ++i)
        {
            const int side = i % 4;
            const int x = 100000 - i, y = i;
            points.emplace_back(side % 2 == 0 ? x : -x, y);
            if (side >= 2)
            {
                std::swap(points.back().first, points.back().second);
            }
        }
        compare(points);
        std::ranges::sort(points);
        compare(points);
        std::ranges::reverse(points);
        compare(points);
        std::ranges::shuffle(points, random);
        for (auto &p : points)
        {
            p.first *= 16384;
            p.second *= 16384;
        }
        compare(points);
    }
}
