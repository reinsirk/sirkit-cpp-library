// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_TEST_POLYGON_SOURCE
#define SIRKIT_TEST_POLYGON_SOURCE "../../../Geometry/Polygon.cpp"
#endif
#include SIRKIT_TEST_POLYGON_SOURCE

#include <algorithm>
#include <boost/multiprecision/cpp_int.hpp>
#include <cassert>
#include <cstdint>
#include <limits>
#include <random>
#include <vector>

namespace
{
using P = sirkit::geo::PointI;
using Points = std::vector<P>;
using Wide = boost::multiprecision::int256_t;
constexpr auto lo = std::numeric_limits<std::int64_t>::min();
constexpr auto hi = std::numeric_limits<std::int64_t>::max();

Wide orient(P a, P b, P c)
{
    return (Wide(b.x) - a.x) * (Wide(c.y) - a.y) - (Wide(b.y) - a.y) * (Wide(c.x) - a.x);
}

Wide norm(P a, P b)
{
    const Wide x = Wide(b.x) - a.x, y = Wide(b.y) - a.y;
    return x * x + y * y;
}

// 256ビット整数でラッピング法を行い、辺上では最も遠い点だけを残す。
Points gift_wrap(const Points &input)
{
    if (input.empty()) return {};
    Points result{*std::min_element(input.begin(), input.end())};
    for (;;)
    {
        const P a = result.back();
        P b = a;
        for (P c : input)
        {
            const auto d = orient(a, b, c);
            if (d < 0 || (d == 0 && norm(a, b) < norm(a, c))) b = c;
        }
        if (b == result.front()) return result;
        result.push_back(b);
        assert(result.size() <= input.size());
    }
}

void check(Points input)
{
    const auto expected = gift_wrap(input);
    assert(sirkit::geo::convex_hull(input) == expected);
    std::sort(input.begin(), input.end());
    assert(sirkit::convex_hull_sorted(input) == expected);
    using Small = sirkit::geo::Point<std::int64_t, std::int32_t>;
    std::vector<Small> other;
    for (const P p : input) other.push_back({p.x, p.y});
    std::reverse(other.begin(), other.end());
    const auto hull = sirkit::geo::convex_hull(other);
    assert(hull.size() == expected.size());
    for (std::size_t i = 0; i < hull.size(); ++i)
        assert(hull[i].x == expected[i].x && hull[i].y == expected[i].y);
}
}

int main()
{
    check({});
    check({{lo, lo}, {hi, hi}, {hi, lo}, {lo, hi}, {lo, lo}, {-1, -1}});
    check({{hi, hi - 1}, {lo, lo}, {hi - 1, hi - 2}}); // 外積の絶対値は1
    check({{hi, 1}, {lo, 1}, {hi, 0}, {lo, 0}});
    check({{hi, hi}, {hi, hi}, {0, 0}, {lo, lo}, {lo, lo}});
    check({{0, hi}, {1, hi}, {2, lo}, {0, lo}});
    check({{2, hi}, {2, hi}, {0, lo}, {0, lo}});
    check({{2, 1}, {0, 0}, {2, 1}, {2, 1}, {0, 0}});
    check({{1, 3}, {0, 1}, {0, lo}});
    const std::int64_t edge[] = {lo, lo + 1, -(1LL << 32), -1, 0, 1, (1LL << 32) - 1, hi - 1, hi};
    Points grid;
    for (auto x : edge)
        for (auto y : edge) grid.push_back({x, y});
    for (const P a : grid)
        for (const P b : grid)
            for (const P c : grid)
                assert(sirkit::detail::convex_hull_wide_turn(a, b, c) == (orient(a, b, c) > 0));

    std::mt19937_64 random(0x42615);
    for (int i = 0; i < 750; ++i)
    {
        Points points;
        const std::size_t count = random() % 65;
        for (std::size_t j = 0; j < count; ++j)
        {
            if (i % 3 == 0) points.push_back(grid[random() % grid.size()]);
            else if (i % 3 == 1) points.push_back({std::int64_t(random()), std::int64_t(random())});
            else points.push_back({lo + (random() & 1 ? 1 : 0), hi - std::int64_t(random() % 3)});
        }
        check(std::move(points));
    }
    // x の共通下位63桁、同じ x が離れて登場する場合と、基数整列の8桁すべてに差がある場合。
    for (int k : {0, 1, 2})
    {
        Points input{{lo, lo}, {lo, hi}, {hi, lo}, {hi, hi}};
        if (k == 0) input.clear();
        for (int i = 0; i < 4096; ++i)
        {
            std::int64_t x = k == 0 ? (i % 3 == 0 ? 0 : lo) : std::int64_t(random());
            std::int64_t y = k == 2 ? std::int64_t(random() % 5) : std::int64_t(random());
            input.push_back({x, y});
        }
        check(std::move(input));
    }
}
