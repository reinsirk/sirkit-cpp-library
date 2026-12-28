// SPDX-License-Identifier: CC0-1.0
#include "Geometry/Half_Plane_Intersection.cpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using IntegerPoint = std::pair<std::int64_t, std::int64_t>;
using Point = std::pair<double, double>;
using sirkit::HalfPlane;

void Expect(bool condition)
{
    if (!condition)
    {
        std::abort();
    }
}

template <class Error, class F>
void ExpectThrow(F operation)
{
    try
    {
        operation();
    }
    catch (const Error &)
    {
        return;
    }
    std::abort();
}

bool Near(const Point &a, const Point &b)
{
    return std::abs(a.first - b.first) <= 1e-9 && std::abs(a.second - b.second) <= 1e-9;
}

std::vector<Point> Brute(const std::vector<HalfPlane> &constraints, const IntegerPoint &lo, const IntegerPoint &hi)
{
    auto lines = constraints;
    lines.insert(lines.end(), {{1, 0, hi.first}, {-1, 0, -lo.first}, {0, 1, hi.second}, {0, -1, -lo.second}});
    std::vector<Point> points;
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        for (std::size_t j = 0; j < i; ++j)
        {
            const auto [a, b, c] = lines[i];
            const auto [d, e, f] = lines[j];
            auto det = a * e - b * d;
            auto x = c * e - b * f;
            auto y = a * f - c * d;
            if (det == 0)
            {
                continue;
            }
            if (det < 0)
            {
                det = -det;
                x = -x;
                y = -y;
            }
            const bool feasible = std::ranges::all_of(lines, [&](const auto &h)
                                                      {
                                                          return h.a * x + h.b * y <= h.c * det;
                                                      });
            if (feasible)
            {
                const Point p(static_cast<double>(x) / det, static_cast<double>(y) / det);
                if (std::ranges::none_of(points, [&](const auto &v)
                                         {
                                             return Near(p, v);
                                         }))
                {
                    points.push_back(p);
                }
            }
        }
    }
    return points;
}

void Compare(std::vector<HalfPlane> lines, IntegerPoint lo, IntegerPoint hi)
{
    const auto current = sirkit::half_plane_intersection(lines, lo, hi);
    const auto expected = Brute(lines, lo, hi);
    bool equal = current.size() == expected.size();
    for (const auto &p : expected)
    {
        equal &= std::ranges::count_if(current, [&](const auto &v)
                                       {
                                           return Near(p, v);
                                       }) == 1;
    }
    if (!equal)
    {
        std::cerr << "bounds " << lo.first << ' ' << lo.second << ' ' << hi.first << ' ' << hi.second << '\n';
        for (const auto &[a, b, c] : lines)
        {
            std::cerr << a << ' ' << b << ' ' << c << '\n';
        }
        std::cerr << "vertices " << current.size() << ' ' << expected.size() << '\n';
        std::abort();
    }
    for (std::size_t i = 0; current.size() > 2 && i < current.size(); ++i)
    {
        const auto [ax, ay] = current[i];
        const auto [bx, by] = current[(i + 1) % current.size()];
        const auto [cx, cy] = current[(i + 2) % current.size()];
        Expect((bx - ax) * (cy - by) - (by - ay) * (cx - bx) > -1e-9);
    }
}

void Random()
{
    std::mt19937 rng(5321838);
    for (int iter = 0; iter < 7500; ++iter)
    {
        const int n = rng() % 16;
        std::vector<HalfPlane> lines;
        for (int i = 0; i < n; ++i)
        {
            const int a = static_cast<int>(rng() % 11) - 5;
            const int b = static_cast<int>(rng() % 11) - 5;
            const int c = static_cast<int>(rng() % 71) - 30;
            lines.push_back({a, b, c});
            if (rng() % 5 == 0)
            {
                lines.push_back({2 * a, 2 * b, 2 * c});
            }
        }
        const int low_x = static_cast<int>(rng() % 11) - 10;
        const int low_y = static_cast<int>(rng() % 11) - 10;
        const int delta_x = iter % 4 == 0 ? 0 : rng() % 26;
        const int delta_y = iter % 9 == 0 ? 0 : rng() % 26;
        Compare(std::move(lines), {low_x, low_y}, {low_x + delta_x, low_y + delta_y});
    }
}

using Polygon = std::vector<IntegerPoint>;

Polygon MakePolygon(std::mt19937 &rng)
{
    for (;;)
    {
        Polygon points(11);
        for (auto &[x, y] : points)
        {
            x = 2 * (static_cast<int>(rng() % 13) - 6);
            y = 2 * (static_cast<int>(rng() % 13) - 6);
        }
        std::ranges::sort(points);
        points.erase(std::unique(points.begin(), points.end()), points.end());
        Polygon hull;
        for (int pass = 0; pass < 2; ++pass)
        {
            const auto start = hull.size();
            for (const auto &[x, y] : points)
            {
                while (hull.size() >= start + 2)
                {
                    const auto [a, b] = hull[hull.size() - 2];
                    const auto [c, d] = hull.back();
                    if ((c - a) * (y - b) > (d - b) * (x - a))
                    {
                        break;
                    }
                    hull.pop_back();
                }
                hull.emplace_back(x, y);
            }
            hull.pop_back();
            std::ranges::reverse(points);
        }
        if (hull.size() > 2)
        {
            Polygon result;
            auto previous = hull.back();
            for (auto point : hull)
            {
                if (rng() % 2 == 0)
                {
                    result.emplace_back((previous.first + point.first) / 2, (previous.second + point.second) / 2);
                }
                result.push_back(point);
                if (rng() % 5 == 0)
                {
                    result.push_back(point);
                }
                previous = point;
            }
            std::rotate(result.begin(), result.begin() + rng() % result.size(), result.end());
            return result;
        }
    }
}

void ComparePolygons(const Polygon &a, const Polygon &b)
{
    std::vector<HalfPlane> constraints;
    for (const auto *polygon : {&a, &b})
    {
        auto u = polygon->back();
        for (const auto &v : *polygon)
        {
            constraints.push_back({v.second - u.second, u.first - v.first,
                                   u.first * v.second - u.second * v.first});
            u = v;
        }
    }
    const auto expected = Brute(constraints, {-100, -100}, {100, 100});
    const auto actual = sirkit::convex_polygon_intersection(a, b);
    Expect(actual.size() == expected.size());
    for (const auto &p : expected)
    {
        Expect(std::ranges::count_if(actual, [&](const auto &q) { return Near(p, q); }) == 1);
    }
    if (actual.size() >= 3)
    {
        for (std::size_t i = 0; i < actual.size(); ++i)
        {
            const auto [x, y] = actual[i];
            const auto [u, v] = actual[(i + 1) % actual.size()];
            const auto [s, t] = actual[(i + 2) % actual.size()];
            Expect((u - x) * (t - y) > (v - y) * (s - x));
        }
    }
}

void Polygons()
{
    std::mt19937 rng(580417);
    for (int iter = 0; iter < 2500; ++iter)
    {
        const auto a = MakePolygon(rng);
        auto b = iter % 5 == 0 ? a : MakePolygon(rng);
        const auto dx = iter % 3 == 0 ? 0 : static_cast<int>(rng() % 51) - 25;
        const auto dy = iter % 7 == 0 ? 0 : static_cast<int>(rng() % 51) - 25;
        for (auto &[x, y] : b)
        {
            x += dx;
            y += dy;
        }
        ComparePolygons(a, b);
    }
    Polygon a{{3, -2}, {3, 1}, {3, 4}, {3, 4}, {0, 4}, {-3, 4}, {-3, -2}};
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        std::rotate(a.begin(), a.begin() + 1, a.end());
        ComparePolygons(a, {{3, 0}, {6, 0}, {6, 2}, {3, 2}});
        ComparePolygons(a, {{3, 4}, {9, 5}, {6, 7}});
        ComparePolygons(a, {{-10, 5}, {5, 5}, {0, 10}});
        ComparePolygons(a, {{-2, 0}, {1, -1}, {0, 1}});
        ComparePolygons(a, {{0, 6}, {-6, 0}, {0, -6}, {6, 0}});
    }
    constexpr std::int64_t k = 1'000'000'000;
    const Polygon left{{-k, -k}, {k, -k}, {k, k}};
    const Polygon right{{-k, k}, {-k, -k}, {k, k}};
    const auto common = sirkit::convex_polygon_intersection(left, right);
    Expect(common.size() == 2);
    Expect(std::ranges::find(common, Point{-k, -k}) != common.end());
    Expect(std::ranges::find(common, Point{k, k}) != common.end());
    // 一端を共有する2辺の行列式が2。分子や分母を先にdoubleに丸めると端点がずれる。
    const Polygon upper{{-k, -1}, {k - 1, 1}, {k, 100}, {-k, 100}};
    const Polygon lower{{-k, -100}, {k, -100}, {k - 2, 1}, {-k, -1}};
    const auto thin = sirkit::convex_polygon_intersection(upper, lower);
    Expect(thin.size() == 3);
    if constexpr (std::numeric_limits<long double>::digits >= 64)
    {
        Expect(std::ranges::find(thin, Point{-k, -1}) != thin.end());
    }
    ExpectThrow<std::out_of_range>([&]{
        const Polygon invalid{{-k, -k}, {k, 0}, {0, k + 1}};
        (void)sirkit::convex_polygon_intersection(left, invalid);
    });
}

constexpr std::int64_t kBound = 1'000'000'000;

// 各制約を整数格子上で直接判定する。商や直線同士の交点は使わない。
void CheckSlice(const sirkit::HalfPlaneIndex &index, const std::vector<HalfPlane> &lines, std::int64_t x)
{
    auto accepts = [&](const HalfPlane &h, std::int64_t y) { return h.a * x + h.b * y <= h.c; };
    std::int64_t lo = -kBound, hi = kBound;
    for (const auto &h : lines)
    {
        if (accepts(h, lo) && accepts(h, hi))
        {
            continue;
        }
        if (!accepts(h, lo) && !accepts(h, hi))
        {
            lo = 1;
            hi = 0;
            break;
        }
        auto ok = accepts(h, lo) ? lo : hi;
        auto bad = accepts(h, lo) ? hi : lo;
        while (std::abs(ok - bad) > 1)
        {
            const auto mid = (ok + bad) / 2;
            (accepts(h, mid) ? ok : bad) = mid;
        }
        (h.b < 0 ? lo : hi) = ok;
    }
    const auto expected = lo > hi ? std::nullopt : std::optional<IntegerPoint>{{lo, hi}};
    Expect(index.y_range(x) == expected);
    for (const auto y : {-kBound, kBound, x, lo, hi, lo - 1, hi + 1})
    {
        if (-kBound <= y && y <= kBound)
        {
            Expect(index.contains({x, y}) == (lo <= y && y <= hi));
        }
    }
}

void Index()
{
    using sirkit::HalfPlaneIndex;
    constexpr auto k = kBound;
    const std::vector<std::vector<HalfPlane>> fixtures{
        {}, {{0, 0, 0}}, {{0, 0, -1}}, {{2, 0, -1}, {-3, 0, 7}},
        {{2, 0, -1}, {-1, 0, 0}}, {{1, 1, 0}, {-1, -1, 0}},
        {{0, 2, 1}, {0, -2, -1}}, {{1, 3, -2}, {1, 2, -2}, {2, 4, -4}, {1, 2, -3}},
        {{-4, 1, 0}, {-2, 1, 5}, {0, 1, 12}, {1, 1, 2}, {3, 1, -2}},
        {{-2 * k, 2 * k, 2 * k * k}, {2 * k, 2 * k, -2 * k * k}},
        {{2 * k - 1, 2 * k, 2 * k * k}, {2 * k, 2 * k, -2 * k * k}},
        {{-2 * k, -2 * k, -2 * k * k}, {1 - 2 * k, -2 * k, 2 * k * k}},
        {{-1, 1, 0}, {0, 1, -k}, {1, 1, 0}, {0, -1, k}},
    };
    for (const auto &planes : fixtures)
    {
        const HalfPlaneIndex original(planes);
        auto copy = original;
        HalfPlaneIndex moved(std::move(copy));
        Expect(copy.y_range(k) == IntegerPoint{-k, k});
        copy = std::move(moved);
        Expect(moved.y_range(-k) == IntegerPoint{-k, k});
        moved = original;
        auto &alias = copy;
        copy = std::move(alias);
        for (const auto x : {-k, 1 - k, k - 1, k})
        {
            CheckSlice(copy, planes, x);
            CheckSlice(moved, planes, x);
        }
        for (int x = -20; x <= 20; ++x)
        {
            CheckSlice(original, planes, x);
        }
    }
    ExpectThrow<std::out_of_range>([&] { (void)HalfPlaneIndex{}.contains({0, k + 1}); });
    ExpectThrow<std::out_of_range>([&] { (void)HalfPlaneIndex{}.y_range(-k - 1); });
    const HalfPlane bad{0, 3 * k, 0};
    ExpectThrow<std::out_of_range>([&] { (void)HalfPlaneIndex(std::span(&bad, 1)); });
    std::mt19937_64 rng(452911);
    for (int t = 0; t < 1600; ++t)
    {
        std::vector<HalfPlane> planes;
        const auto coordinate = [&] { return static_cast<std::int64_t>(rng() % (2 * k + 1)) - k; };
        const auto small = [&] { return static_cast<std::int64_t>(rng() % 25) - 12; };
        const auto length = rng() % 49;
        for (std::size_t i = 0; i < length; ++i)
        {
            if (t % 4 == 0)
            {
                planes.push_back({small(), small(), small()});
            }
            else
            {
                const auto a = coordinate(), b = coordinate(), c = coordinate() * coordinate();
                planes.push_back({a, t % 4 == 1 ? b : std::abs(b), t % 4 == 2 ? c : std::abs(c)});
            }
        }
        const HalfPlaneIndex index(planes);
        for (int j = 0; j < 12; ++j)
        {
            CheckSlice(index, planes, small());
            CheckSlice(index, planes, coordinate());
        }
    }
}

void Limits()
{
    Compare({}, {-8, -8}, {9, 10});
    Compare({{0, 0, 3}, {1, 1, 0}, {-1, -1, 0}}, {-5, -5}, {5, 5});
    Compare({{0, 0, -1}}, {0, 0}, {2, 2});
    Compare({{1, 0, 2}, {-1, 0, -2}, {0, 1, 3}, {0, -1, -3}}, {-10, -10}, {10, 10});
    Compare({{1, 0, 0}, {-1, 0, -10}}, {-20, -20}, {20, 20});
    constexpr std::int64_t k = 1000000000;
    const std::vector<HalfPlane> extreme{
        {2 * k, 2 * k, 2 * k * k},
        {-2 * k, 2 * k, 2 * k * k},
        {-2 * k, -2 * k, 2 * k * k},
        {2 * k, -2 * k, 2 * k * k},
    };
    const auto diamond = sirkit::half_plane_intersection(extreme, {-k, -k}, {k, k});
    Expect(diamond.size() == 4);
    for (auto [x, y] : diamond)
    {
        Expect(std::abs(x) + std::abs(y) == k);
    }
    constexpr std::int64_t x = 210000;
    constexpr std::int64_t y = -100000;
    const std::vector<HalfPlane> near_parallel{
        {2 * k, 2 * k - 1, 2 * k * x + (2 * k - 1) * y},
        {2 * k - 1, 2 * k - 2, (2 * k - 1) * x + (2 * k - 2) * y},
    };
    const auto polygon = sirkit::half_plane_intersection(near_parallel, {-k, -k}, {k, k});
    Expect(std::ranges::any_of(polygon, [&](const auto &p)
                               {
                                   return Near(p, {x, y});
                               }));
    ExpectThrow<std::out_of_range>([&]
                                   {
                                       (void)sirkit::half_plane_intersection({}, {-k - 1, 0}, {k, k});
                                   });
    ExpectThrow<std::out_of_range>([&]
                                   {
                                       (void)sirkit::half_plane_intersection({}, {0, 0}, {k, k + 1});
                                   });
    ExpectThrow<std::invalid_argument>([]
                                       {
                                           (void)sirkit::half_plane_intersection({}, {1, 2}, {0, 4});
                                       });
    ExpectThrow<std::invalid_argument>([]
                                       {
                                           (void)sirkit::half_plane_intersection({}, {1, 2}, {5, 1});
                                       });
    for (const HalfPlane h : {HalfPlane{2 * k + 1, 0, 0}, {0, -2 * k - 1, 0}, {0, 0, 2 * k * k + 1}})
    {
        ExpectThrow<std::out_of_range>([&]
                                       {
                                           (void)sirkit::half_plane_intersection(std::span(&h, 1), {-k, -k}, {k, k});
                                       });
    }
    const std::vector<IntegerPoint> a{{0, 0}, {4, 0}, {4, 4}, {0, 4}};
    const std::vector<IntegerPoint> b{{4, 0}, {7, 0}, {7, 4}, {4, 4}};
    const std::vector<IntegerPoint> c{{4, 4}, {7, 4}, {7, 8}, {4, 8}};
    Expect(sirkit::convex_polygon_intersection(a, b).size() == 2);
    Expect(sirkit::convex_polygon_intersection(a, c).size() == 1);
    Expect(sirkit::convex_polygon_intersection({}, b).empty());
    Expect(sirkit::convex_polygon_intersection(a, {}).empty());
}
}

int main()
{
    Random();
    Polygons();
    Index();
    Limits();
}
