// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_TEST_SEGMENT_ALTERNATE_SOURCE
#define SIRKIT_TEST_SEGMENT_ALTERNATE_SOURCE "../../../Geometry/geometory.cpp"
#endif
#include SIRKIT_TEST_SEGMENT_ALTERNATE_SOURCE

#include <boost/multiprecision/cpp_int.hpp>
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace {
template<class Point>
bool ref_intersects(Point a, Point b, Point c, Point d) {
    auto cross = [](Point p, Point q, Point r) {
        return (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x);
    };
    auto overlap = [](int p, int q, int r, int s) {
        return std::max(std::min(p, q), std::min(r, s)) <= std::min(std::max(p, q), std::max(r, s));
    };
    return overlap(a.x, b.x, c.x, d.x) && overlap(a.y, b.y, c.y, d.y) &&
           cross(a, b, c) * cross(a, b, d) <= 0 && cross(c, d, a) * cross(c, d, b) <= 0;
}

template<class Calc>
void check_calculation_type() {
    using Point = sirkit::geo::Point<int, Calc>;
    using Segment = sirkit::geo::Segment<int, Calc>;
    std::array<Point, 9> grid;
    for (int i = 0; i < 9; ++i) grid[i] = {i / 3 - 1, i % 3 - 1};
    for (Point a : grid) for (Point b : grid) for (Point c : grid) for (Point d : grid) {
        assert(sirkit::geo::intersects(Segment{a, b}, Segment{c, d}) == ref_intersects(a, b, c, d));
    }
}

void close_to(long double got, long double want) {
    assert(std::abs(got - want) <= 16 * std::numeric_limits<long double>::epsilon() * std::abs(want));
}

// 長さ1の差が long double への変換で消え得る位置でも、座標差は小さい。
template<class T>
void check_translated() {
    using Point = sirkit::geo::Point<T, T>;
    using Line = sirkit::geo::Line<T, T>;
    using Segment = sirkit::geo::Segment<T, T>;
    for (T x : {std::numeric_limits<T>::min(), std::numeric_limits<T>::max() - 2}) {
        const Point a{x, 0}, b{x, 1}, c{x, -1}, p{x + 1, 0}, q{x + 2, 0};
        assert(distance(p, Segment{a, a}) == p.dist(a));
        assert(distance(p, Segment{c, b}) == 1);
        assert(distance(a, Segment{{x + 1, 1}, {x + 1, -1}}) == 1);
        assert(distance(p, Line{b, c}) == 1);
        assert(distance(b, Line{a, p}) == 1);
        assert(distance(Segment{b, c}, Segment{{x + 1, -1}, {x + 1, 1}}) == 1);
        const Point tip{x + 1, 1};
        close_to(closest_point(q, Segment{a, tip}).y, 1);
        close_to(projection(q, Line{a, tip}).y, 1);
        close_to(reflection(q, Line{a, tip}).y, 2);
        close_to(distance(q, Segment{tip, a}), std::sqrt(2.L));
        close_to(distance(q, Line{a, tip}), std::sqrt(2.L));
    }
}

template<class T>
void check_thin() {
    using Calc = boost::multiprecision::cpp_int;
    using Point = sirkit::geo::Point<T, Calc>;
    using Segment = sirkit::geo::Segment<T, Calc>;
    using Line = sirkit::geo::Line<T, Calc>;
    const Point a{0, 0};
    for (int bits : {30, 50, 60, 61, 62, 100, 126}) {
        if (bits >= std::numeric_limits<T>::digits) continue;
        const T m = T(1) << bits;
        const Point b{m, m - 1}, p{m - 1, m - 2};
        const long double length = std::hypot(static_cast<long double>(m), static_cast<long double>(m - 1));
        // m(m-2)-(m-1)^2 = -1。端点を逆にしても距離は同じ。
        close_to(distance(p, Line{a, b}), 1 / length);
        close_to(distance(p, Line{b, a}), 1 / length);
        close_to(distance(p, Segment{a, b}), 1 / length);
        close_to(distance(p, Segment{b, a}), 1 / length);
        close_to(distance(Point{m - 16, m - 32}, Segment{a, b}), (15.L * m + 16) / length);
        close_to(distance(Point{0, m}, Line{a, b}), static_cast<long double>(m) * m / length);
        // 外積の下位64ビットは bits>=58 で0。上位ワードの繰り下がりと両方の符号も試す。
        const Point d{m, m}, w{m / 2 + 64, m / 2};
        close_to(distance(w, Line{a, d}), 64 / std::sqrt(2.L));
        close_to(distance(w, Segment{d, a}), 64 / std::sqrt(2.L));
        close_to(distance(Point{m - 1, m - 5}, Line{a, b}), (3.L * m + 1) / length);
        // 始点を近い端に取ると、外積の大きさは一方の積のおよそ 2^-24。
        const T u = m - ((T(1) << 24) + 123457);
        close_to(distance(Point{u, u}, Line{b, a}), static_cast<long double>(u) / length);
        close_to(distance(Point{u, u}, Segment{b, a}), static_cast<long double>(u) / length);
    }
}

template<class T>
void check_integer_geometry() {
    if constexpr (std::is_integral_v<T>) {
        check_translated<T>();
        check_thin<T>();
    }
}
} // namespace

int main() {
    assert(sirkit::geo::predicate_sign<int>(-1, 100) == -1);
    assert(sirkit::geo::predicate_sign<int>(0, 100) == 0);
    assert(sirkit::geo::predicate_sign<int>(1, 100) == 1);
    check_calculation_type<long double>();
    check_calculation_type<boost::multiprecision::cpp_rational>();
    check_integer_geometry<std::int64_t>();
#if defined(__SIZEOF_INT128__) && !defined(GEO_DISABLE_INT128) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
    check_integer_geometry<__int128_t>();
#endif
    const sirkit::geo::Point<double> f{3, 4};
    const sirkit::geo::Line<double> axis{{0, 0}, {0, 5}};
    close_to(projection(f, axis).y, 4);
    close_to(closest_point(f, sirkit::geo::Segment<double>{{0, 0}, {0, 5}}).y, 4);
    close_to(distance(f, axis), 3);
    close_to(distance(f, sirkit::geo::Segment<double>{{0, 0}, {0, 5}}), 3);
    close_to(distance(f, sirkit::geo::Segment<double>{{0, 0}, {0, -5}}), 5);
    const sirkit::geo::PointI query{3, 4};
    const sirkit::geo::Segment<std::int64_t> singleton{{0, 0}, {0, 0}}, horizontal{{0, 0}, {6, 0}};
    assert(sirkit::geo::distance(query, singleton) == 5);
    assert(sirkit::geo::distance(query, horizontal) == 4);
    bool rejected = false;
    try {
        (void)projection(query, sirkit::geo::Line<std::int64_t>{{0, 0}, {0, 0}});
    } catch (const std::domain_error&) {
        rejected = true;
    }
    assert(rejected);
}
