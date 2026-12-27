// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_GEO_CONVEX_POLYGON_LOCATOR_DEFINED
#include "../../../Geometry/Convex_Polygon_Locator.cpp"
#endif

#include <algorithm>
#include <boost/multiprecision/cpp_int.hpp>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
using Point = sirkit::geo::Point<std::int64_t, std::int64_t>;
using Locator = sirkit::geo::ConvexPolygonLocator<std::int64_t, std::int64_t>;
using sirkit::geo::Location;
using sirkit::geo::RealPoint;
using Polygon = std::vector<Point>;

std::int64_t Determinant(Point a, Point b, Point c)
{
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

std::vector<Point> Hull(std::vector<Point> points)
{
    std::sort(points.begin(), points.end());
    points.erase(std::unique(points.begin(), points.end()), points.end());
    if (points.size() < 2)
    {
        return points;
    }
    std::vector<Point> hull;
    auto append_chain = [&](auto first, auto last)
    {
        const auto base = hull.size();
        while (first != last)
        {
            while (hull.size() >= base + 2 && Determinant(hull[hull.size() - 2], hull.back(), *first) <= 0)
            {
                hull.pop_back();
            }
            hull.push_back(*first++);
        }
        hull.pop_back();
    };
    append_chain(points.begin(), points.end());
    append_chain(points.rbegin(), points.rend());
    return hull;
}

Location Linear(const std::vector<Point> &hull, Point point)
{
    bool boundary = false;
    for (std::size_t i = 0; i < hull.size(); ++i)
    {
        const Point a = hull[i], b = hull[(i + 1) % hull.size()];
        const auto side = Determinant(a, b, point);
        if (side < 0)
        {
            return Location::Outside;
        }
        if (side == 0 && std::min(a, b) <= point && point <= std::max(a, b))
        {
            boundary = true;
        }
    }
    if (boundary)
    {
        return Location::Boundary;
    }
    return hull.size() >= 3 ? Location::Inside : Location::Outside;
}

std::int64_t Squared(Point a, Point b)
{
    return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y);
}

void Near(long double actual, long double expected)
{
    assert(std::abs(actual - expected) <= 1e-11L * (1 + std::abs(expected)));
}

void Near(RealPoint actual, RealPoint expected)
{
    Near(actual.x, expected.x);
    Near(actual.y, expected.y);
}

// 辺上の点まで含めて凸包を1周した列と比べる。曲がる向きが一定でも星形は除く。
bool ConvexReference(Polygon points, bool strict)
{
    if (points.size() < 3)
    {
        return false;
    }
    const auto hull = Hull(points);
    if (hull.size() < 3 || (strict && hull.size() != points.size()))
    {
        return false;
    }
    Polygon boundary;
    for (std::size_t i = 0; i < hull.size(); ++i)
    {
        const Point a = hull[i], b = hull[(i + 1) % hull.size()];
        const auto begin = boundary.size();
        for (auto p : points)
        {
            if (p != b && Determinant(a, b, p) == 0)
            {
                boundary.push_back(p);
            }
        }
        std::sort(boundary.begin() + begin, boundary.end());
        if (b < a)
        {
            std::reverse(boundary.begin() + begin, boundary.end());
        }
    }
    if (std::adjacent_find(boundary.begin(), boundary.end()) != boundary.end())
    {
        return false;
    }
    std::rotate(points.begin(), std::min_element(points.begin(), points.end()), points.end());
    if (points == boundary)
    {
        return true;
    }
    std::reverse(points.begin() + 1, points.end());
    return points == boundary;
}

void CheckConvexity(const Polygon &points)
{
    assert(sirkit::geo::is_convex_polygon(points) == ConvexReference(points, true));
    assert(sirkit::geo::is_convex_polygon(points, false) == ConvexReference(points, false));
}

void EnumerateOrders(Polygon &points)
{
    CheckConvexity(points);
    if (points.size() == 5)
    {
        return;
    }
    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            points.push_back({x, y});
            EnumerateOrders(points);
            points.pop_back();
        }
    }
}

void CheckDimensions(const auto &locator, const Polygon &hull)
{
    const auto n = hull.size();
    assert(locator.size() == n && locator.empty() == hull.empty());
    assert(std::ranges::equal(locator.vertices(), hull));
    const auto farthest = locator.edge_farthest_vertices();
    const auto diameter = locator.diameter();
    const auto width = locator.minimum_width();
    assert(farthest.size() == n);
    if (n == 0)
    {
        assert(!diameter && !width);
        return;
    }

    std::int64_t largest = 0;
    std::vector<long double> lengths(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto a = hull[i], b = hull[(i + 1) % n];
        std::int64_t height = 0;
        for (const auto p : hull)
        {
            largest = std::max(largest, Squared(a, p));
            height = std::max(height, Determinant(a, b, p));
        }
        assert(farthest[i] < n && Determinant(a, b, hull[farthest[i]]) == height);
        if (n >= 3)
        {
            const auto previous = (farthest[i] + n - 1) % n;
            assert(Determinant(a, b, hull[previous]) < height);
        }
        if (n > 1)
        {
            lengths[i] = height / std::sqrt(static_cast<long double>(Squared(a, b)));
        }
    }
    assert(diameter && diameter->first < n && diameter->second < n);
    assert(diameter->squared_distance == largest && Squared(hull[diameter->first], hull[diameter->second]) == largest);
    // 平行な対辺があるときも、直径を与える全ての対が少なくとも一方向で現れる。
    for (std::size_t i = 0; n >= 3 && i < n; ++i)
    {
        for (std::size_t j = 0; j < i; ++j)
        {
            if (Squared(hull[i], hull[j]) == largest)
            {
                assert(farthest[i] == j || farthest[j] == i);
            }
        }
    }
    assert(width && width->edge < n && width->vertex < n);
    Near(width->width, *std::min_element(lengths.begin(), lengths.end()));
    Near(width->width, lengths[width->edge]);
    const auto from = hull[width->edge], to = hull[(width->edge + 1) % n];
    assert(Determinant(from, to, hull[width->vertex]) == Determinant(from, to, hull[farthest[width->edge]]));
}

void CheckExtrema(const auto &locator, const Polygon &hull, Point direction)
{
    const auto extremes = locator.dot_extrema(direction);
    const auto cross = locator.cross_extrema(direction);
    if (hull.empty())
    {
        assert(!extremes && !cross);
        return;
    }
    const auto det = [&](Point p) { return direction.x * p.y - direction.y * p.x; };
    assert(cross && cross->argmin < hull.size() && cross->argmax < hull.size());
    assert(cross->minimum == det(hull[cross->argmin]));
    assert(cross->maximum == det(hull[cross->argmax]));
    const auto dot = [&](Point p) { return p.x * direction.x + p.y * direction.y; };
    assert(extremes && extremes->argmin < hull.size() && extremes->argmax < hull.size());
    assert(extremes->minimum == dot(hull[extremes->argmin]));
    assert(extremes->maximum == dot(hull[extremes->argmax]));
    for (const auto p : hull)
    {
        assert(cross->minimum <= det(p) && det(p) <= cross->maximum);
        assert(extremes->minimum <= dot(p) && dot(p) <= extremes->maximum);
    }
}

void CheckTangents(const auto &locator, const Polygon &hull, Point q, Location location)
{
    const auto tangents = locator.tangents(q);
    const auto n = hull.size();
    if (location != Location::Outside || n == 0)
    {
        assert(!tangents);
        return;
    }
    assert(tangents);
    const auto cw = tangents->clockwise, ccw = tangents->counterclockwise;
    assert(cw < n && ccw < n);
    for (std::size_t i = 0; i < n; ++i)
    {
        // 両支持線の間に全頂点が入ること、同じ方向なら手前を返すことを調べる。
        const auto low = Determinant(q, hull[cw], hull[i]);
        const auto high = Determinant(q, hull[ccw], hull[i]);
        assert(low >= 0 && high <= 0);
        assert(low != 0 || Squared(q, hull[cw]) <= Squared(q, hull[i]));
        assert(high != 0 || Squared(q, hull[ccw]) <= Squared(q, hull[i]));
        if (n >= 3)
        {
            const bool visible = Determinant(hull[i], hull[(i + 1) % n], q) < 0;
            assert(visible == ((i + n - ccw) % n < (cw + n - ccw) % n));
        }
    }
}

void CheckNearest(const auto &locator, const Polygon &hull, Point q, Location location)
{
    const auto nearest = locator.nearest(q);
    if (hull.empty())
    {
        assert(!nearest);
        return;
    }
    assert(nearest);
    if (location != Location::Outside)
    {
        Near(nearest->point, {static_cast<long double>(q.x), static_cast<long double>(q.y)});
        Near(nearest->distance, 0);
        return;
    }
    long double best = -1;
    RealPoint expected;
    for (std::size_t i = 0; i < hull.size(); ++i)
    {
        const auto a = hull[i], b = hull[(i + 1) % hull.size()];
        const long double dx = b.x - a.x, dy = b.y - a.y;
        const auto t = a == b ? 0.0L : std::clamp(((q.x - a.x) * dx + (q.y - a.y) * dy) / (dx * dx + dy * dy), 0.0L, 1.0L);
        const RealPoint p{a.x + dx * t, a.y + dy * t};
        const long double distance = std::hypot(p.x - q.x, p.y - q.y);
        if (best < 0 || distance < best)
        {
            best = distance;
            expected = p;
        }
    }
    Near(nearest->point, expected);
    Near(nearest->distance, best);
}

void CheckPoint(const auto &locator, const Polygon &hull, Point q)
{
    const Location location = Linear(hull, q);
    assert(locator.locate(q) == location);
    CheckExtrema(locator, hull, q);
    CheckTangents(locator, hull, q, location);
    CheckNearest(locator, hull, q, location);
}

struct Cut
{
    int count = 0;
    RealPoint first{}, last{};
    bool interior = false;
};

struct Ratio
{
    std::int64_t numerator = 0, denominator = 1;
    bool operator<(Ratio other) const
    {
        return numerator * other.denominator < other.numerator * denominator;
    }
};

enum class Domain { Line, Ray, Segment };

// 全辺と交わるパラメータを整数の比で列挙し、最後に対象の範囲で切る。
// 頂点の二重計上や共線の場合も最小・最大の比較には丸めが入らない。
Cut Clip(const Polygon &hull, Point a, Point b, Domain domain)
{
    if (a == b)
    {
        const auto location = Linear(hull, a);
        const RealPoint p{static_cast<long double>(a.x), static_cast<long double>(a.y)};
        return location == Location::Outside ? Cut{} : Cut{1, p, p, location == Location::Inside};
    }
    const auto dx = b.x - a.x, dy = b.y - a.y;
    bool hit = false, positive = false, negative = false;
    Ratio lo, hi;
    const auto add = [&](Ratio t)
    {
        if (t.denominator < 0)
        {
            t = {-t.numerator, -t.denominator};
        }
        if (!hit || t < lo)
        {
            lo = t;
        }
        if (!hit || hi < t)
        {
            hi = t;
        }
        hit = true;
    };
    for (std::size_t i = 0; i < hull.size(); ++i)
    {
        const auto p = hull[i], q = hull[(i + 1) % hull.size()];
        const auto s = Determinant(a, b, p), t = Determinant(a, b, q);
        positive |= s > 0;
        negative |= s < 0;
        if (s == 0)
        {
            add({dx * (p.x - a.x) + dy * (p.y - a.y), Squared(a, b)});
        }
        if ((s < 0 && t > 0) || (s > 0 && t < 0))
        {
            add({Determinant(a, p, q), t - s});
        }
    }
    if (domain != Domain::Line)
    {
        lo = std::max(lo, Ratio{0, 1});
    }
    if (domain == Domain::Segment)
    {
        hi = std::min(hi, Ratio{1, 1});
    }
    if (!hit || hi < lo)
    {
        return {};
    }
    const auto at = [&](Ratio t)
    {
        const auto lambda = static_cast<long double>(t.numerator) / t.denominator;
        return RealPoint{a.x + dx * lambda, a.y + dy * lambda};
    };
    return {lo < hi ? 2 : 1, at(lo), at(hi), lo < hi && positive && negative};
}

void CheckSection(const auto &section, const Cut &expected)
{
    assert(section.count == expected.count);
    assert(section.through_interior == expected.interior);
    if (section.count > 0)
    {
        Near(section.first, expected.first);
        Near(section.last, expected.last);
    }
}

void CheckCuts(const auto &locator, const Polygon &hull, Point a, Point b)
{
    CheckSection(locator.segment_intersection(a, b), Clip(hull, a, b, Domain::Segment));
    if (a != b)
    {
        CheckSection(locator.ray_intersection(a, b), Clip(hull, a, b, Domain::Ray));
        const auto whole = Clip(hull, a, b, Domain::Line);
        CheckSection(locator.line_intersection(a, b), whole);
        const auto x = a.y - b.y, y = b.x - a.x;
        CheckSection(locator.line_intersection(x, y, a.x * x + a.y * y), whole);
    }
}

template <class Range>
concept CanView = requires(Range &&vertices)
{
    sirkit::geo::convex_polygon_view(std::forward<Range>(vertices));
};

static_assert(CanView<Polygon &> && CanView<const Polygon &> && CanView<std::span<const Point>>);
static_assert(!CanView<Polygon> && !CanView<const Polygon>);
using View = decltype(sirkit::geo::convex_polygon_view(std::declval<const Polygon &>()));
static_assert(!std::is_constructible_v<View, Polygon &&> && !std::is_constructible_v<View, const Polygon &&>);

void CheckGrid(const auto &locator, const Polygon &hull, const Polygon &grid)
{
    CheckDimensions(locator, hull);
    for (auto p : grid)
    {
        CheckPoint(locator, hull, p);
        for (auto q : grid)
        {
            CheckCuts(locator, hull, p, q);
        }
    }
}

// 同じ凸包でも先頭を変えると、頂点 0 と両隣の辞書順や見える辺の折り返しが変わる。
void CheckViews(Polygon vertices, const Polygon &grid = {})
{
    for (std::size_t k = 0; k < std::max<std::size_t>(vertices.size(), 1); ++k)
    {
        if (k != 0)
        {
            std::rotate(vertices.begin(), vertices.begin() + 1, vertices.end());
        }
        const auto view = sirkit::geo::convex_polygon_view(vertices);
        const auto span = sirkit::geo::convex_polygon_view(std::span<const Point>{vertices});
        assert(view.vertices().data() == vertices.data() && span.vertices().data() == vertices.data());
        CheckGrid(view, vertices, grid);
        CheckPoint(span, vertices, {0, 0});
        if (vertices.size() >= 2)
        {
            const Point a = vertices[0];
            for (const Point b : {vertices[1], vertices.back()})
            {
                const Point p{2 * a.x - b.x, 2 * a.y - b.y}, q{2 * b.x - a.x, 2 * b.y - a.y};
                CheckPoint(view, vertices, p);
                CheckPoint(span, vertices, q);
                CheckCuts(span, vertices, p, q);
            }
        }
    }
}

void BoundaryCases()
{
    // 線分を逆向きに渡しても、両側の延長線からは近い端を選ぶ。
    const Point reversed[] = {{1, 0}, {0, 0}};
    const auto segment = sirkit::geo::convex_polygon_view(std::span{reversed});
    assert(segment.vertices().data() == reversed);
    for (const Point q : {Point{-1, 0}, Point{2, 0}})
    {
        CheckPoint(segment, {{1, 0}, {0, 0}}, q);
    }
    const Polygon star{{0, 4}, {2, -3}, {-3, 1}, {3, 1}, {-2, -3}};
    assert(!sirkit::geo::is_convex_polygon(star, false));
    CheckConvexity(star);
    CheckConvexity({{0, 0}, {1, 0}, {0, 1}, {0, 0}, {1, 0}, {0, 1}});
    CheckConvexity({{0, 0}, {2, 0}, {1, 0}, {3, 0}, {3, 3}, {0, 3}});
    CheckConvexity({{0, 0}, {2, 0}, {1, 1}, {2, 2}, {0, 2}});
    Polygon order;
    EnumerateOrders(order);

    Polygon grid;
    for (int x = -3; x <= 3; ++x)
    {
        for (int y = -3; y <= 3; ++y)
        {
            grid.push_back({x, y});
        }
    }
    for (const auto &input : std::vector<Polygon>{
        {}, {{1, 1}, {1, 1}}, {{0, -2}, {0, 2}}, {{2, 0}, {-2, 0}},
        {{2, -2}, {1, -1}, {0, 0}, {-2, 2}, {2, -2}},
        {{-2, -2}, {2, -2}, {2, 2}, {-2, 2}},
        {{-2, -2}, {2, -1}, {1, 2}},
        {{-3, -2}, {3, -2}, {1, 0}, {-1, 0}},
        {{-2, -1}, {0, -2}, {2, -1}, {2, 1}, {0, 2}, {-2, 1}},
        {{-2, 2}, {-1, 2}, {0, 2}, {2, 2}, {2, -2}, {-2, -2}, {-2, 1}}})
    {
        const auto hull = Hull(input);
        CheckConvexity(input);
        CheckGrid(Locator(input), hull, grid);
        CheckViews(hull, grid);
    }

    const Locator square({{0, 0}, {4, 0}, {4, 4}, {0, 4}});
    CheckSection(square.line_intersection(2, 2, 3), {2, {0, 1.5L}, {1.5L, 0}, true});
    CheckSection(square.line_intersection(-2, -2, -3), {2, {1.5L, 0}, {0, 1.5L}, true});
#ifndef SKIP_RUNTIME_CHECKS
    const auto invalid = [](auto call)
    {
        try
        {
            call();
            assert(false);
        }
        catch (const std::invalid_argument &)
        {
        }
    };
    for (const auto &locator : {square, Locator{}})
    {
        const Point p{1, 1};
        invalid([&] { (void)locator.line_intersection(0, 0, 1); });
        invalid([&] { (void)locator.line_intersection(p, p); });
        invalid([&] { (void)locator.ray_intersection(p, p); });
    }
#endif
}

void LargeCoefficients()
{
    using Big = boost::multiprecision::cpp_int;
    using Vertex = sirkit::geo::Point<std::int64_t, Big>;
    const std::vector<Vertex> square{{0, 0}, {4, 0}, {4, 4}, {0, 4}};
    const auto view = sirkit::geo::convex_polygon_view(square);
    // -direction.y は座標型には入らない。外積は計算型で求める。
    const auto extreme = view.cross_extrema({0, INT64_MIN}).value();
    assert(extreme.minimum == 0 && extreme.maximum == (Big(1) << 65));
    assert(view.line_intersection(1, 0, 0).count == 2);
    assert(view.line_intersection(1, 1, 0).count == 1);
#ifndef SKIP_RUNTIME_CHECKS
    try
    {
        (void)view.line_intersection(0, 0, 1);
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
#endif
    constexpr int exponent = std::numeric_limits<long double>::max_exponent;
    for (int k : {0, exponent - 6, exponent - 2, exponent, 2 * exponent})
    {
        const Big z = Big(1) << k;
        for (int x = 1; x <= 3; ++x)
        {
            const auto section = view.line_intersection(z, 0, x * z);
            assert(section.count == 2 && section.through_interior);
            Near(section.first, {static_cast<long double>(x), 4});
            Near(section.last, {static_cast<long double>(x), 0});
            const auto reverse = view.line_intersection(-z, 0, -x * z);
            Near(reverse.first, section.last);
            Near(reverse.last, section.first);
        }
        // 法線に非常に大きな成分があっても、交点を挟む辺での差だけは小さい。
        const auto diagonal = view.line_intersection(z, 2, 4 * z + 1);
        assert(diagonal.count == 2 && diagonal.through_interior);
        Near(diagonal.last, {4, 0.5L});
    }
}

void RoundingCases()
{
    constexpr sirkit::geo::Epsilon eps{0.25L, 0.125L};
    static_assert(eps.tolerance(-0.0L) == 0.25L);
    static_assert(eps.tolerance(-2) == 0.5L && eps.tolerance(2) == 0.5L);
    const Locator square({{-2, -2}, {2, -2}, {2, 2}, {-2, 2}});
    for (int k = -4; k <= 4; ++k)
    {
        const auto normal = Point{1, 0}.rotated90(k);
        const auto extremes = square.dot_extrema(normal);
        assert(extremes->minimum == -2 && extremes->maximum == 2);
        assert(square.line_intersection(normal.x, normal.y, 0).through_interior);
    }
    const auto corner = square.nearest({-3, 3})->point;
    const auto outside = std::nextafter(1.5L, 0.0L);
    assert(corner.almost_equal({-1.5L, 1.5L}, eps));
    assert(!corner.almost_equal({-outside, 1.5L}, eps));
    assert(!corner.almost_equal({-1.5L, outside}, eps));

    // 両交点の y 座標の差は 1 / (n(n-1))。近似座標が重なっても区別する。
    constexpr std::int64_t t = 1'000'000'000'000'000'000, n = 1'000'000'000;
    const Locator thin({{t, t}, {t + n, t + 1}, {t + n - 1, t + 1}});
    const Point p{t + 1, t}, q{t + 1, t + 1};
    for (const auto &cut : {thin.line_intersection(p, q), thin.ray_intersection(p, q),
                            thin.segment_intersection(p, q), thin.segment_intersection(q, p)})
    {
        assert(cut.count == 2 && cut.through_interior);
    }
    assert(thin.ray_intersection(q, {t + 1, t + 2}).count == 0);

    // 内積は計算型に収まるが、内積同士の差は収まらない。
    const Locator unit({{-1, -1}, {1, -1}, {1, 1}, {-1, 1}});
    CheckSection(unit.line_intersection(0, INT64_MAX, INT64_MAX - 1), {2, {-1, 1}, {1, 1}, true});
    CheckSection(unit.line_intersection(0, INT64_MAX, 1 - INT64_MAX), {2, {-1, -1}, {1, -1}, true});
    const Locator positive({{0, 0}, {1, 0}, {1, 1}, {0, 1}});
    CheckSection(positive.line_intersection(INT64_MIN, 0, INT64_MIN), {2, {1, 0}, {1, 1}, false});
    CheckSection(positive.line_intersection(INT64_MIN, 0, INT64_MIN + 1), {2, {1, 0}, {1, 1}, true});
}

// 大きな平行移動で辺の両端が同じ浮動小数点数に丸まっても距離は変わらない。
template <class T>
void CheckTranslated(T x)
{
    if constexpr (std::signed_integral<T>)
    {
        using P = sirkit::geo::Point<T, T>;
        const sirkit::geo::ConvexPolygonLocator<T, T> square(
            {{x, 0}, {x + 2, 0}, {x + 2, 2}, {x, 2}});
        for (auto p : {P{x + 1, -1}, P{x + 1, 3}, P{x - 1, 0}, P{x + 3, 2}})
        {
            Near(square.nearest(p)->distance, 1);
        }
        Near(square.nearest({x + 5, 6})->distance, 5);
        Near(square.nearest({x - 3, -4})->distance, 5);
    }
}

// 座標差は T の上限を超える。差と二乗距離は C に収まる。
template <class T, class C>
void CheckWide(T e)
{
    using P = sirkit::geo::Point<T, C>;
    const std::vector<P> input{{-e, -3}, {e, -3}, {e, 3}, {-e, 3}};
    assert(sirkit::geo::is_convex_polygon(input));
    const sirkit::geo::ConvexPolygonLocator<T, C> locator(input);
    const C d = C(2) * e;
    assert(locator.diameter()->squared_distance == d * d + 36);
    Near(locator.minimum_width()->width, 6);
    assert(locator.edge_farthest_vertices().size() == 4);
    const auto extremes = locator.dot_extrema({e, 0});
    assert(extremes && extremes->minimum == -C(e) * e && extremes->maximum == C(e) * e);
    const auto tangents = locator.tangents({0, 4});
    assert(tangents && tangents->clockwise == 3 && tangents->counterclockwise == 2);
    const auto nearest = locator.nearest({0, 4});
    assert(nearest);
    Near(nearest->distance, 1);
    Near(nearest->point, {0, 3});
    const long double x = e;
    const Cut horizontal{2, {-x, 0}, {x, 0}, true};
    CheckSection(locator.line_intersection(P{-e, 0}, P{e, 0}), horizontal);
    CheckSection(locator.ray_intersection(P{-e, 0}, P{e, 0}), horizontal);
    CheckSection(locator.segment_intersection(P{-e, 0}, P{e, 0}), horizontal);
}

// 水平・垂直な2辺からの幅は h。傾いた上辺では h²/√(h²+1) に縮む。
// 残る辺の幅の二乗は h² + (h-1)²/((h-1)²+1)。丸め前の最小値は上辺だけ。
template <class C>
void NearlyEqualWidths(std::int64_t h)
{
    using P = sirkit::geo::Point<std::int64_t, C>;
    using Index = sirkit::geo::ConvexPolygonLocator<std::int64_t, C>;
    const Index last({{0, h - 1}, {1, 0}, {h, 0}, {h, h}});
    assert(last.minimum_width()->edge == 3);
    // 90度回転させ、最小の候補が先頭になる順序でも比べる。
    const Index first({P{-h, h}, {1 - h, 0}, {0, 1}, {0, h}});
    assert(first.minimum_width()->edge == 0);
}

void RandomPolygons()
{
    Locator empty;
    assert(empty.locate({0, 0}) == Location::Outside);
    const Locator one({{2, 3}, {2, 3}, {2, 3}});
    assert(one.locate({2, 3}) == Location::Boundary && one.locate({2, 4}) == Location::Outside);
    const Locator line({{4, 5}, {3, 4}, {2, 3}, {3, 4}, {4, 5}});
    assert(line.locate({3, 4}) == Location::Boundary && line.locate({4, 5}) == Location::Boundary);
    assert(line.locate({1, 2}) == Location::Outside);
    assert(line.locate({5, 6}) == Location::Outside && line.locate({2, 4}) == Location::Outside);
    const Locator square({{-1000000000, -1000000000}, {1000000000, -1000000000}, {1000000000, 1000000000}, {-1000000000, 1000000000}});
    assert(square.locate({0, 0}) == Location::Inside);
    assert(square.locate({1000000000, 1000000000}) == Location::Boundary);

    std::mt19937 random(152921);
    for (int trial = 0; trial < 450; ++trial)
    {
        std::vector<Point> points(20 + random() % 120);
        for (auto &point : points)
        {
            point.x = 2 * (static_cast<int>(random() % 201) - 100);
            point.y = 2 * (static_cast<int>(random() % 201) - 100);
        }
        const auto hull = Hull(std::move(points));
        std::vector<Point> input;
        for (std::size_t i = 0; i < hull.size(); ++i)
        {
            const Point a = hull[i], b = hull[(i + 1) % hull.size()];
            input.push_back(a);
            input.push_back(a);
            input.push_back({(a.x + b.x) / 2, (a.y + b.y) / 2});
        }
        if (trial % 2)
        {
            std::reverse(input.begin(), input.end());
        }
        std::rotate(input.begin(), input.begin() + random() % input.size(), input.end());
        input.push_back(input.front());
        CheckConvexity(hull);
        CheckConvexity(input);
        CheckViews(hull);
        const Locator locator(std::move(input));
        CheckDimensions(locator, hull);
        for (std::size_t i = 0; i < hull.size(); ++i)
        {
            const Point a = hull[i], b = hull[(i + 1) % hull.size()];
            CheckPoint(locator, hull, a);
            CheckPoint(locator, hull, {2 * a.x - b.x, 2 * a.y - b.y});
            CheckExtrema(locator, hull, {b.y - a.y, a.x - b.x});
            CheckCuts(locator, hull, a, b);
            const Point midpoint{(a.x + b.x) / 2, (a.y + b.y) / 2};
            CheckPoint(locator, hull, midpoint);
        }
        for (int i = 0; i < 100; ++i)
        {
            const Point point{static_cast<int>(random() % 481) - 240, static_cast<int>(random() % 481) - 240};
            CheckPoint(locator, hull, point);
            if (i < 16)
            {
                CheckCuts(locator, hull, point, hull[i % hull.size()]);
                CheckCuts(locator, hull, point, {-point.y, point.x});
            }
        }
    }
}
} // namespace

int main()
{
    BoundaryCases();
    RoundingCases();
    LargeCoefficients();
    CheckTranslated(std::int64_t{1} << 60);
    RandomPolygons();
    CheckWide<std::int32_t, std::int64_t>(1'500'000'000);
    NearlyEqualWidths<std::int64_t>(2'000'000'000);
#if defined(__SIZEOF_INT128__) && !defined(GEO_DISABLE_INT128) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
    CheckTranslated(__int128_t{1} << 85);
    CheckWide<std::int64_t, __int128_t>(5'000'000'000'000'000'000LL);
    NearlyEqualWidths<__int128_t>(8'000'000'000'000'000'000LL);
#endif
}
