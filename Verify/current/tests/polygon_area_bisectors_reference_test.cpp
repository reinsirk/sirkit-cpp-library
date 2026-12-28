// SPDX-License-Identifier: CC0-1.0
#include "../../../Geometry/Polygon_Area_Bisectors.cpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Polygon = sirkit::PolygonAreaBisectors;
using Point = Polygon::Point;
using Real = long double;
using XY = std::pair<Real, Real>;

void Expect(bool value)
{
    if (!value)
    {
        std::abort();
    }
}

bool Close(Real a, Real b)
{
    return std::abs(a - b) <= 1e-11L * std::max(1.L, std::abs(b));
}

Real Cross(XY p, XY a, XY b)
{
    return (a.first - p.first) * (b.second - p.second) - (a.second - p.second) * (b.first - p.first);
}

void Verify(const std::vector<Point> &points)
{
    const Polygon polygon(points);
    const auto n = polygon.size();
    Expect(n == points.size());
    const auto [shortest, longest] = polygon.length_range();
    Expect(0 < shortest && shortest <= longest);
    Real total = 0;
    for (std::size_t i = 0; i < n; ++i)
    {
        total += Cross({0, 0}, points[i], points[(i + 1) % n]);
    }
    auto check = [&](Point p)
    {
        const auto [first, second] = polygon.bisect(p);
        const auto a = polygon.position(first);
        const auto b = polygon.position(second);
        Expect(first.edge != second.edge);
        Expect(Close(Cross(p, a, b), 0));
        const auto length = std::hypot(b.first - a.first, b.second - a.second);
        Expect(length >= shortest - 1e-10L && length <= longest + 1e-10L);
        Real area = 0;
        auto i = (first.edge + 1) % n;
        while (i != second.edge)
        {
            const auto j = (i + 1) % n;
            area += Cross(a, points[i], points[j]);
            i = j;
        }
        area += Cross(a, points[i], b);
        Expect(Close(2 * area, total));
        return length;
    };
    Real largest_at_vertex = 0;
    for (const auto &p : points)
    {
        largest_at_vertex = std::max(largest_at_vertex, check(p));
    }
    Expect(Close(largest_at_vertex, longest));
    for (int x = -9; x <= 9; ++x)
    {
        for (int y = -9; y <= 9; ++y)
        {
            check({x, y});
        }
    }
}

void Queries()
{
    for (auto points : std::vector<std::vector<Point>>{
             {{0, 0}, {6, 0}, {3, 10}},
             {{-10, 0}, {10, 0}, {0, 2}},
             {{0, 0}, {12, 0}, {12, 5}, {0, 5}},
             {{-5, 1}, {-1, -3}, {7, -3}, {8, 0}, {5, 6}, {0, 8}},
             {{0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 1}, {4, 3}, {3, 4}, {2, 4}, {1, 4}, {0, 4}}})
    {
        for (int direction = 0; direction < 2; ++direction)
        {
            for (std::size_t i = 0; i < points.size(); ++i)
            {
                Verify(points);
                std::rotate(points.begin(), points.begin() + 1, points.end());
            }
            std::ranges::reverse(points);
        }
    }
    for (std::int64_t h : {1, 4, 17, 1000000000})
    {
        constexpr std::int64_t w = 1000000000;
        const std::vector<Point> box{{-w, -h}, {w, -h}, {w, h}, {-w, h}};
        Polygon polygon(box);
        const auto [minimum, maximum] = polygon.length_range();
        Expect(Close(minimum, 2 * h) && Close(maximum, 2 * std::hypot(Real(w), Real(h))));
        const auto line = polygon.bisect({w, 0});
        const auto a = polygon.position(line.first);
        const auto b = polygon.position(line.second);
        Expect(Close(std::abs(a.first - b.first), 2 * w) && Close(a.second, 0) && Close(b.second, 0));
    }
}

// 行列式1の写像で細長い形にしても、同じ頂点順なら選んだ弦の辺上比は変わらない。
void Shear()
{
    const std::vector<Point> source{{-3, -2}, {2, -3}, {4, -1}, {1, 3}, {-2, 2}};
    const auto transform = [](Point p) -> Point
    {
        const auto x = p.first + 200000000 * p.second;
        return {x, x + p.second};
    };
    auto image = source;
    std::ranges::transform(source, image.begin(), transform);
    const Polygon original(source), slender(image);
    for (int x = -4; x <= 4; ++x)
    {
        for (int y = -4; y <= 4; ++y)
        {
            const auto a = original.bisect({x, y});
            const auto b = slender.bisect(transform({x, y}));
            Expect(a.first.edge == b.first.edge && Close(a.first.ratio, b.first.ratio));
            Expect(a.second.edge == b.second.edge && Close(a.second.ratio, b.second.ratio));
        }
    }
}

#ifndef SKIP_RUNTIME_CHECKS
template <class Error, class Callback>
void Throws(Callback callback)
{
    try
    {
        callback();
        Expect(false);
    }
    catch (const Error &)
    {
    }
}

void Invalid()
{
    for (const auto &v : std::vector<std::vector<Point>>{
             {}, {{0, 0}}, {{0, 0}, {0, 1}}, {{0, 1}, {0, 2}, {0, 3}},
             {{0, 0}, {2, 0}, {0, 2}, {0, 0}},
             {{0, 0}, {3, 0}, {1, 1}, {3, 3}, {0, 3}},
             {{0, 4}, {3, -3}, {-4, 1}, {4, 1}, {-3, -3}}})
    {
        Throws<std::invalid_argument>([&] { (void)Polygon(v); });
    }
    const std::vector<Point> v{{-1, 0}, {1, 0}, {1, 1}};
    Polygon polygon(v);
    for (Point p : std::vector<Point>{{1000000001, 0}, {-1000000001, 0}, {0, -1000000001}, {0, 1000000001}})
    {
        Throws<std::out_of_range>([&] { (void)polygon.bisect(p); });
        Throws<std::out_of_range>([&] { (void)Polygon(std::vector<Point>{{0, 0}, {1, 1}, p}); });
    }
    for (auto p : std::vector<Polygon::BoundaryPoint>{{3, 0}, {1, -0.1L}, {0, 2},
                                                       {0, std::numeric_limits<Real>::quiet_NaN()}})
    {
        Throws<std::out_of_range>([&] { (void)polygon.position(p); });
    }
    const auto copy = polygon;
    const auto moved = std::move(polygon);
    Expect(polygon.size() == 0 && copy.length_range() == moved.length_range());
    Throws<std::logic_error>([&] { (void)polygon.length_range(); });
    Throws<std::logic_error>([&] { (void)polygon.bisect({0, 0}); });
    polygon = copy;
    Expect(polygon.size() == 3);
}
#endif
} // namespace

int main()
{
    Queries();
    Shear();
#ifndef SKIP_RUNTIME_CHECKS
    Invalid();
#endif
}
