// SPDX-License-Identifier: CC0-1.0
#include "Geometry/Polygon_Chord_Moments.cpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Moments = sirkit::PolygonChordMoments;
using Point = Moments::Point;

void Expect(bool condition)
{
    if (!condition)
    {
        std::abort();
    }
}

template <class Exception, class F>
void ExpectThrow(F operation)
{
    try
    {
        operation();
    }
    catch (const Exception &)
    {
        return;
    }
    std::abort();
}

std::int64_t Cross(const Point &a, const Point &b, const Point &c)
{
    const auto x1 = b.first - a.first;
    const auto y1 = b.second - a.second;
    const auto x2 = c.first - a.first;
    const auto y2 = c.second - a.second;
    return x1 * y2 - y1 * x2;
}

std::vector<Point> MakeHull(std::vector<Point> points)
{
    std::sort(points.begin(), points.end());
    std::vector<Point> hull;
    const auto build = [&](auto first, auto last)
    {
        const auto offset = hull.size();
        for (auto i = first; i != last; ++i)
        {
            while (hull.size() > offset + 1 && Cross(hull[hull.size() - 2], hull.back(), *i) <= 0)
            {
                hull.pop_back();
            }
            hull.push_back(*i);
        }
        hull.pop_back();
    };
    build(points.begin(), points.end());
    build(points.rbegin(), points.rend());
    return hull;
}

void CheckResult(const Moments::Result &result, const std::vector<Point> &polygon)
{
    std::int64_t area2 = 0;
    long double x = 0, y = 0;
    for (std::size_t i = 2; i < polygon.size(); ++i)
    {
        const auto &a = polygon[0];
        const auto &b = polygon[i - 1];
        const auto &c = polygon[i];
        const auto cross = Cross(a, b, c);
        area2 += cross;
        x += static_cast<long double>(cross) * (a.first + b.first + c.first);
        y += static_cast<long double>(cross) * (a.second + b.second + c.second);
    }
    Expect(result.signed_area2 == area2);
    Expect(result.centroid.has_value() == (area2 != 0));
    if (area2 != 0)
    {
        const auto [actual_x, actual_y] = *result.centroid;
        Expect(std::abs(x / (3.L * area2) - actual_x) <= 3e-7L);
        Expect(std::abs(y / (3.L * area2) - actual_y) <= 3e-7L);
    }
}

void CheckChord(const std::vector<Point> &points, std::int32_t numerator, std::int32_t denominator)
{
    const Moments polygon(points);
    const auto answer = polygon.closest_area_chord(numerator, denominator);
    const auto n = points.size();
    if (n < 4)
    {
        Expect(!answer);
        return;
    }
    Expect(answer.has_value() && answer->from < n && answer->to < n);
    const auto length = (answer->to + n - answer->from) % n;
    Expect(2 <= length && length <= n - 2);
    Expect(answer->signed_area2 == polygon.slice_area2(answer->from, answer->to));

    // 扇状に分割した三角形の和で両方向の面積を求める。比較は目標を丸めずに行う。
    std::int64_t total = 0;
    for (std::size_t j = 2; j < n; ++j)
    {
        total += Cross(points[0], points[j - 1], points[j]);
    }
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
    using Wide = __int128_t;
#else
    using Wide = std::int64_t;
    if (std::abs(total) > std::numeric_limits<Wide>::max() / denominator)
    {
        return;
    }
#endif
    auto error = [&](std::int64_t area)
    {
        const Wide diff = Wide(area) * denominator - Wide(total) * numerator;
        return diff < 0 ? -diff : diff;
    };
    const auto best = error(answer->signed_area2);
    for (std::size_t i = 0; i < n; ++i)
    {
        std::int64_t area = 0;
        for (std::size_t d = 2; d <= n - 2; ++d)
        {
            const auto j = (i + d) % n;
            area += Cross(points[i], points[(i + d - 1) % n], points[j]);
            Expect(area == polygon.slice_area2(i, j));
            Expect(best <= error(area));
        }
    }
}

void Fractions()
{
    // 始点0の終点を二分探索する境界。全対角線と比べ、時計回りや同一直線上の頂点も調べる。
    for (const int n : {255, 256, 257})
    {
        std::vector<Point> points;
        for (int x = 0; x < n; ++x)
        {
            points.emplace_back(x, x * x);
        }
        CheckChord(points, 0, 1);
        CheckChord(points, 1, 4);
        CheckChord(points, 1, 1);
        std::ranges::reverse(points);
        CheckChord(points, 1, 3);
        points.clear();
        for (int i = 0; i < n - 2; ++i)
        {
            points.emplace_back(i, 0);
        }
        points.emplace_back(n - 3, 5);
        points.emplace_back(0, 5);
        CheckChord(points, 1, 2);
    }
    // 中心対称で、二分探索の最初の対角線が厳密に二等分する。
    std::vector<Point> symmetric;
    for (int i = 0; i < 128; ++i)
    {
        symmetric.emplace_back(i, i * i - 20000);
    }
    for (int i = 0; i < 128; ++i)
    {
        symmetric.emplace_back(-i, 20000 - i * i);
    }
    CheckChord(symmetric, 1, 2);
    CheckChord({}, 0, 1);
    const std::vector<Point> triangle{{0, 0}, {1, 0}, {0, 1}};
    CheckChord(triangle, 1, 2);
    for (auto points : std::vector<std::vector<Point>>{
             {{0, 0}, {3, 0}, {3, 1}, {0, 3}},
             {{0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 1}, {2, 2}, {0, 1}},
             {{0, 0}, {4, 0}, {6, 1}, {5, 3}, {4, 4}, {0, 5}, {-1, 2}},
             {{0, 0}, {1, 0}, {2, 0}, {3, 0}}})
    {
        for (int direction = 0; direction < 2; ++direction)
        {
            for (std::size_t i = 0; i < points.size(); ++i)
            {
                std::rotate(points.begin(), points.begin() + 1, points.end());
                for (int q = 1; q <= 25; ++q)
                {
                    for (int p = 0; p <= q; ++p)
                    {
                        CheckChord(points, p, q);
                    }
                }
                CheckChord(points, 1073741823, 2147483647);
                CheckChord(points, 1073741824, 2147483647);
            }
            std::reverse(points.begin(), points.end());
        }
    }
}

void Differential()
{
    std::mt19937 rng(2973813);
    for (int trial = 0; trial < 310; ++trial)
    {
        const std::int64_t magnitude = trial % 3 == 0 ? 999999999 : 7000;
        const auto coordinate = [&]()
        {
            return static_cast<std::int64_t>(rng() % (2 * magnitude + 1)) - magnitude;
        };
        std::vector<Point> points;
        for (int i = 0; i < 30; ++i)
        {
            const auto x = coordinate();
            const auto y = coordinate();
            points.emplace_back(x, y);
        }
        auto hull = MakeHull(std::move(points));
        if (trial % 2 == 1)
        {
            std::reverse(hull.begin(), hull.end());
        }
        const Moments moments(hull);
        CheckResult(moments.total(), hull);
        CheckChord(hull, trial % 32, 31);
        CheckChord(hull, 1, 4);
        CheckChord(hull, 0, 1);
        CheckChord(hull, 1, 1);
        CheckChord(hull, 2147483646, 2147483647);
        for (std::size_t a = 0; a < hull.size(); ++a)
        {
            for (std::size_t b = 0; b < hull.size(); ++b)
            {
                std::vector<Point> slice{hull[a]};
                for (std::size_t i = a; i != b;)
                {
                    i = (i + 1) % hull.size();
                    slice.push_back(hull[i]);
                }
                CheckResult(moments.slice(a, b), slice);
                Expect(moments.slice(a, b).signed_area2 == moments.slice_area2(a, b));
            }
        }
    }
}

long double ClipArea(const std::vector<Point> &vertices, Point p, Point q)
{
    std::vector<std::pair<long double, long double>> cut;
    auto a = vertices.back();
    for (auto b : vertices)
    {
        const auto x = Cross(p, q, a), y = Cross(p, q, b);
        if ((x < 0) != (y < 0))
        {
            const auto t = static_cast<long double>(x) / (x - y);
            cut.emplace_back(a.first + t * (b.first - a.first), a.second + t * (b.second - a.second));
        }
        if (y >= 0)
        {
            cut.emplace_back(b);
        }
        a = b;
    }
    long double area = 0;
    for (std::size_t i = 0; i < cut.size(); ++i)
    {
        const auto [x, y] = cut[i];
        const auto [u, v] = cut[(i + 1) % cut.size()];
        area += x * v - y * u;
    }
    return std::abs(area) / 2;
}

void CutArea()
{
    std::mt19937 random(256673);
    const auto point = [&]() -> Point
    {
        return {static_cast<int>(random() % 23) - 11, static_cast<int>(random() % 23) - 11};
    };
    for (int test = 0; test < 1200; ++test)
    {
        std::vector<Point> input(18);
        std::ranges::generate(input, point);
        std::ranges::sort(input);
        input.erase(std::unique(input.begin(), input.end()), input.end());
        auto hull = MakeHull(input);
        for (auto &[x, y] : hull)
        {
            x *= 2;
            y *= 2;
        }
        std::vector<Point> vertices;
        Point prev = hull.back();
        for (auto v : hull)
        {
            vertices.emplace_back((prev.first + v.first) / 2, (prev.second + v.second) / 2);
            vertices.push_back(v);
            prev = v;
        }
        std::rotate(vertices.begin(), vertices.begin() + random() % vertices.size(), vertices.end());
        for (int order = 0; order < 2; ++order)
        {
            const Moments polygon(vertices);
            for (std::size_t i = 0; i < 48; ++i)
            {
                const auto p = i % 3 == 0 ? point() : vertices[i % vertices.size()];
                const auto q = i % 2 == 0 ? point() : vertices[(i + 1) % vertices.size()];
                if (p == q)
                {
                    continue;
                }
                const auto expected = ClipArea(vertices, p, q);
                Expect(std::abs(polygon.cut_area(p, q) - expected) < 1e-11L);
            }
            std::ranges::reverse(vertices);
        }
    }
    constexpr std::int64_t k = 1'000'000'000;
    const Moments box(std::vector<Point>{{-k, -k}, {k, -k}, {k, k}, {-k, k}});
    Expect(box.cut_area({k - 1, k}, {k, k - 1}) == 0.5L);
    Expect(box.cut_area({k, k}, {-k, -k}) == 2e18L);
    Expect(box.cut_area({k, -k}, {k, k}) == 4e18L);
    Expect(box.cut_area({k, k}, {k, -k}) == 0);
    const Moments triangle(std::vector<Point>{{0, 0}, {k, 0}, {0, k}});
    // 原点と交点2つの三角形。巨大な全体から引くと面積が0に丸まる。
    const auto small = triangle.cut_area({1, -1}, {2 - k, k - 1});
    Expect(std::abs(small * (2.L * k * (k - 1)) - 1) < 1e-14L);
    // 面積1/2の細い三角形。交点の座標を丸めてから引くと縦幅が失われる。
    const Moments narrow(std::vector<Point>{{0, 0}, {k - 1, k - 2}, {k, k - 1}});
    for (const std::int64_t x : {1, 100'000'000})
    {
        const auto area = narrow.cut_area({x, 0}, {x, 1});
        const auto exact = static_cast<long double>(x * x) / (2.L * k * (k - 1));
        Expect(std::abs(area / exact - 1) < 1e-14L);
    }
    Expect(Moments({}).cut_area({0, 0}, {1, 1}) == 0);
    Expect(Moments(std::vector<Point>{{0, 0}, {1, 1}}).cut_area({0, 0}, {1, 0}) == 0);
#ifndef SKIP_RUNTIME_CHECKS
    ExpectThrow<std::invalid_argument>([&] { (void)box.cut_area({0, 1}, {0, 1}); });
    ExpectThrow<std::out_of_range>([&] { (void)box.cut_area({0, 1}, {0, k + 1}); });
    ExpectThrow<std::out_of_range>([&] { (void)box.cut_area({-k - 1, 0}, {0, 1}); });
#endif
}

void LimitsAndLifetime()
{
    using Number = std::int64_t;
    constexpr Number k = 1000000000;
    const std::vector<Point> box{{-k, -k}, {k, -k}, {k, k}, {-k, k}};
    const Moments polygon(box);
    const auto area = polygon.total();
    Expect(polygon.size() == 4);
    Expect(area.signed_area2 == 8 * k * k && area.centroid == std::pair{0., 0.});
    CheckChord(box, 2147483646, 2147483647);
    Expect(polygon.closest_area_chord(2147483646, 2147483647)->signed_area2 == 4 * k * k);
    auto copy = polygon;
    const Moments moved(std::move(copy));
    CheckResult(moved.slice(0, 2), std::vector<Point>{box.begin(), box.begin() + 3});
    Expect(!copy.closest_area_chord(1, 4));
    Expect(copy.size() == 0 && !copy.total().centroid && copy.total().signed_area2 == 0);
    copy = moved;
    Expect(copy.size() == 4);
    const Moments empty({});
    Expect(empty.size() == 0 && !empty.total().centroid);
    const std::vector<Point> segment{{10, 8}, {3, 5}};
    Expect(!Moments(segment).total().centroid);
    const std::vector<Point> slender{
        {k - 10, k - 9},
        {k - 8, k - 7},
        {k - 9, k - 7},
    };
    Expect(Moments(slender).total().signed_area2 == 2);
    Expect(Moments(slender).total().centroid->first == k - 9.);

#ifndef SKIP_RUNTIME_CHECKS
    ExpectThrow<std::invalid_argument>([&] { (void)moved.closest_area_chord(0, 0); });
    ExpectThrow<std::invalid_argument>([&] { (void)moved.closest_area_chord(-1, 3); });
    ExpectThrow<std::invalid_argument>([&] { (void)moved.closest_area_chord(4, 3); });
    ExpectThrow<std::out_of_range>([&] { (void)moved.slice_area2(0, 4); });
    ExpectThrow<std::out_of_range>([&]
                                   {
                                       (void)moved.slice(4, 1);
                                   });
    ExpectThrow<std::out_of_range>([&]
                                   {
                                       (void)moved.slice(2, 4);
                                   });
    ExpectThrow<std::out_of_range>([&]
                                   {
                                       (void)empty.slice(0, 0);
                                   });
#endif
    ExpectThrow<std::out_of_range>([&]
                                   {
                                       const std::vector<Point> vertices{{0, k + 1}};
                                       Moments outside(vertices);
                                   });
    ExpectThrow<std::out_of_range>([&]
                                   {
                                       const std::vector<Point> vertices{{-k - 1, 0}};
                                       Moments outside(vertices);
                                   });

    // Twice the same oriented boundary has an integral area outside int64.
    auto twice = box;
    twice.insert(twice.end(), box.begin(), box.end());
    ExpectThrow<std::overflow_error>([&]
                                     {
                                         (void)Moments(twice).total();
                                     });
}
}

int main()
{
    Fractions();
    CutArea();
    Differential();
    LimitsAndLifetime();
}
