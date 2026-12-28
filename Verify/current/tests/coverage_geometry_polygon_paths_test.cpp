// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_TEST_POLYGON_SOURCE
#define SIRKIT_TEST_POLYGON_SOURCE "../../../Geometry/Polygon.cpp"
#endif
#include SIRKIT_TEST_POLYGON_SOURCE

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {
using namespace sirkit::geo;

template<class Error, class Operation>
void rejects(Operation operation) {
    try {
        operation();
    } catch (const Error&) {
        return;
    }
    assert(false);
}

void point_operations() {
    const PointI p{3, 4}, q{0, 0};
    const std::vector<PointI> rotations{{3, 4}, {-4, 3}, {-3, -4}, {4, -3}};
    for (int k = -4; k <= 4; ++k) assert(p.rotated90(k) == rotations[(k + 4) % 4]);
    const PointI sum{4, 2}, doubled{6, 8};
    assert((p + PointI{1, -2} == sum));
    assert(p * 2 == doubled && p.dist2(q) == 25 && p.dist(q) == 5);
    assert((PointLD{6, 8} / 2.0L == PointLD{3, 4}));
    const std::vector<PointI> points{p, q, sum, doubled};
    assert(points[0] + points[1] == p);
    assert(points[0] * 2 == points[3]);
    assert(points[0].dist2(points[1]) == 25);
    std::ostringstream text;
    text << p;
    assert(text.str() == "(3,4)");
    rejects<std::domain_error>([] { (void)(PointLD{1, 2} / 0.0L); });
    rejects<std::domain_error>([] { (void)PointLD{}.normalized(); });
#ifndef SKIP_RUNTIME_CHECKS
    const auto infinity = std::numeric_limits<long double>::infinity();
    rejects<std::domain_error>([&] { (void)PointLD{infinity, 1}.normalized(); });
    rejects<std::domain_error>([&] { (void)PointLD{1, infinity}.normalized(); });
#endif
}

using Coordinate = PointI::Value;
void check_corner_cut(Coordinate side, bool triangle = false) {
    // (side+1)x+side*y <= 1 で切り取った小さな三角形。両方向から同じ交点を求められる。
    std::vector<PointI> box{{0, 0}, {side, 0}, {side, side}, {0, side}};
    if (triangle) box = {{0, 0}, {1, 0}, {0, side}};
    const Line<Coordinate> cutter{{1, -1}, {1 - side, side}};
    const auto close = [](long double x, long double y) {
        return std::abs(x - y) <= 8 * std::numeric_limits<long double>::epsilon() * std::abs(y);
    };
    for (int k = 0; k < 2; ++k) {
        const auto cut = convex_cut(box, cutter);
        assert(cut.size() == 3 && cut[0] == RealPoint{});
        const auto x = cut[1 + k], y = cut[2 - k];
        assert(x.y == 0 && y.x == 0);
        assert(close(x.x, 1.L / (side + 1)) && close(y.y, 1.L / side));
        assert(close(area(cut), 0.5L / side / (side + 1)));
        std::reverse(box.begin() + 1, box.end());
    }
}

void check_rectangle(Coordinate width, Coordinate height) {
    const std::vector<PointI> expected{{0, 0}, {width, 0}, {width, height}, {0, height}};
    auto data = expected;
    for (int i = 0; i < 2100; ++i) data.push_back({width * (i % 5) / 4, height * (i % 7) / 6});
    assert(sirkit::geo::convex_hull(data) == expected);
    std::sort(data.begin(), data.end());
    assert(sirkit::convex_hull_sorted(data) == expected);
}

void compare_generic_hull(std::vector<PointI> points)
{
    const auto actual = sirkit::geo::convex_hull(points);
    std::sort(points.begin(), points.end());
    assert(actual == sirkit::convex_hull_sorted(points));
}

void check_hull_orders()
{
    compare_generic_hull({{4, 1}, {4, 1}});
    compare_generic_hull({{4, 1}, {5, 3}});
    compare_generic_hull({{5, 3}, {4, 1}});
    compare_generic_hull({{1, -2}, {1, -2}, {2, 0}, {0, 1}});
    compare_generic_hull({{0, 0}, {3, 4}, {2, 1}, {2, 1}, {4, 5}});
    compare_generic_hull({{0, 0}, {5, 2}, {4, 0}, {2, 3}, {1, 2}, {0, -1}, {3, 0}});
    // 短い降順区間、離れた隣接交換、末尾の挿入を、整列方法が変わる点数で調べる。
    for (int n : {15, 16, 17, 63, 64, 65, 100, 2047, 2048})
    {
        std::vector<PointI> order;
        for (int i = 0; i < n; ++i) order.push_back({i, i % 17});
        std::reverse(order.begin() + 2, order.end() - 2);
        compare_generic_hull(order);
        std::reverse(order.begin() + 2, order.end() - 2);
        std::swap(order[4], order[5]);
        std::swap(order[10], order[11]);
        compare_generic_hull(order);
        std::swap(order[4], order[5]);
        std::swap(order[10], order[11]);
        order.back() = order[3];
        compare_generic_hull(order);
        order.back() = {-1, 1};
        compare_generic_hull(order);
        for (int i = 0; i < n; ++i) order[i] = {(i * 7) % n, i % 3};
        order[2] = order[0];
        compare_generic_hull(order);
    }
    // 1列、1行、同一点と、末尾1点または2区間の併合で整列できる順序。
    compare_generic_hull(std::vector<PointI>(256, {-3, -7}));
    compare_generic_hull({{1, -1}, {1, 0}, {1, -5}});
    compare_generic_hull({{1, 2}, {-2, 2}, {0, 2}});
    std::vector<PointI> runs;
    for (int i = 0; i < 2048; ++i) runs.push_back({i, i % 47});
    std::reverse(runs.begin(), runs.end());
    compare_generic_hull(runs);
    std::swap(runs[5], runs[6]);
    compare_generic_hull(runs); // 両端が最大・最小でも途中は逆順になっていない。
    std::swap(runs[5], runs[6]);
    std::reverse(runs.begin(), runs.end());
    std::rotate(runs.begin(), runs.begin() + 1, runs.end());
    compare_generic_hull(runs);
    std::rotate(runs.begin(), runs.begin() + 713, runs.end());
    compare_generic_hull(runs);
    const auto lo = std::numeric_limits<Coordinate>::lowest();
    const auto hi = std::numeric_limits<Coordinate>::max();
    const std::vector<PointI> full{{lo, lo}, {hi, lo}, {hi, hi}, {lo, hi}};
    assert(sirkit::geo::convex_hull(std::vector<PointI>{{hi, hi}, {lo, lo}, {lo, hi}, {hi, lo}}) == full);
    std::vector<PointI> thin;
    for (int i = 0; i < 4096; ++i) thin.push_back({i, i % 8});
    std::swap(thin[1], thin[2]);
    std::swap(thin[3], thin[4]);
    compare_generic_hull(thin);
    // 第1座標だけでなく第2座標でも32ビットの幅を超える。
    compare_generic_hull({{4, hi}, {3, 0}, {5, lo}});
    compare_generic_hull({{hi, 0}, {2, 2}, {lo, 3}});
    compare_generic_hull({{4, 17}, {3, 0}, {5, 9}});
    // 横座標だけの整列、共通下位ビットを除いた直接集計と、その切り替え付近。
    for (int n : {255, 256, 257, 2047, 2048, 4096})
    {
        for (int width : {5, 63, 65, 89, 12345})
        {
            std::vector<PointI> points;
            for (int i = 0; i < n; ++i)
            {
                const Coordinate x = (i * 73 % (width + 1)) * 256 - 950;
                points.push_back({x, i * 97 % 97'003 - 500});
            }
            points[0].y = points[1].y;
            compare_generic_hull(points);
        }
    }
    // 直接集計の中に空の列があり、左右端に複数の点がある。
    std::vector<PointI> dense;
    for (int i = 0; i < 512; ++i)
        dense.push_back({Coordinate(i % 3 == 0 ? 0 : i % 3 == 1 ? 3 : 7) * (Coordinate{1} << 32), i % 11});
    compare_generic_hull(dense);
    // 4隅の標本、境界上の点、標本にだけ内点が多い場合も結果は同じ。
    for (int k : {0, 511, 512, 513, 1000})
    {
        std::vector<PointI> points(4096);
        for (int i = 0; i < 4096; ++i)
            points[i] = {i, i * 13 % 2 == 0 ? -4096 : 4096};
        for (int j = 0; j < k; ++j) points[16 + j * 4] = {2048, 0};
        points[0] = {0, 4096};
        points[4] = {4096, 4096};
        points[8] = {0, -4096};
        points[12] = {4096, -4096};
        points[1] = {256, -3840};
        points[2] = {3840, 3584};
        compare_generic_hull(points);
        points[4] = {2048, 0};
        compare_generic_hull(points);
    }
    std::vector<PointI> wide;
    for (int i = 0; i < 4096; ++i)
        wide.push_back({(i * 617 % 3001) * (Coordinate{1} << 27), i % 13});
    compare_generic_hull(wide);
    wide.front().x = std::numeric_limits<Coordinate>::max() / 128;
    compare_generic_hull(wide);
    wide.front().x = wide[1].x;
    wide.back().x = 1;
    compare_generic_hull(wide);
}

void polygon_operations() {
    const auto hull_capacity = std::vector<PointI>{}.max_size();
    assert(sirkit::detail::convex_hull_reserve_size(hull_capacity - 1, hull_capacity) == hull_capacity);
    rejects<std::length_error>([&] {
        (void)sirkit::detail::convex_hull_reserve_size(hull_capacity, hull_capacity);
    });
    check_hull_orders();

    const std::vector<PointI> collinear{{0, 0}, {1, 1}, {2, 2}};
    assert(!centroid(collinear));
    assert(contains(std::vector<PointI>{{1, 1}}, PointI{1, 1}) == Location::Boundary);
    assert(contains(std::vector<PointI>{{1, 1}}, PointI{0, 1}) == Location::Outside);
    const std::vector<PointD> square{{0, 0}, {2, 0}, {2, 2}, {0, 2}};
    assert(contains(square, PointD{1, 0}) == Location::Boundary);
    assert(contains(square, PointD{0.5, 0.5}) == Location::Inside);
    assert(contains(square, PointD{3, 0}) == Location::Outside);
    const Line<Coordinate> cutter{{0, 2}, {2, 0}};
    assert(convex_cut(std::vector<PointI>{}, cutter).empty());
    assert(convex_cut(std::vector<PointI>{{0, 0}}, cutter).empty());
    assert((convex_cut(std::vector<PointI>{{1, 1}}, cutter) == std::vector<RealPoint>{{1, 1}}));
    assert((convex_cut(std::vector<PointI>{{0, 0}, {2, 2}}, cutter) == std::vector<RealPoint>{{1, 1}, {2, 2}}));
    assert((convex_cut(std::vector<PointI>{{2, 2}, {0, 0}}, cutter) == std::vector<RealPoint>{{2, 2}, {1, 1}}));
    assert((convex_cut(std::vector<PointI>{{1, 1}, {2, 2}}, cutter) == std::vector<RealPoint>{{1, 1}, {2, 2}}));
    rejects<std::domain_error>([&] { (void)convex_cut(collinear, Line<Coordinate>{{0, 0}, {0, 0}}); });
    const std::vector<PointI> closed{{0, 0}, {2, 0}, {2, 0}, {2, 2}, {0, 2}, {0, 0}};
    const std::vector<RealPoint> expected{{2, 0}, {2, 2}, {0, 2}};
    assert(convex_cut(closed, cutter) == expected);
    const std::vector<RealPoint> expected_closed{{0, 0}, {2, 0}, {2, 2}, {0, 2}};
    assert((convex_cut(closed, Line<Coordinate>{{0, -1}, {2, -1}}) == expected_closed));
    assert((convex_cut(closed, Line<Coordinate>{{0, 3}, {2, 3}}).empty()));
    assert((!on_segment(PointI{1, 1}, Segment<Coordinate>{{0, 0}, {2, 0}})));

#ifndef SKIP_RUNTIME_CHECKS
    rejects<std::invalid_argument>([] { (void)sirkit::convex_hull_sorted(std::vector<PointI>{{2, 0}, {0, 0}}); });
#endif
    check_rectangle(100, 10);
    check_corner_cut(1'000'000'000);
#if defined(__SIZEOF_INT128__)
    if constexpr (sizeof(PointI::Calc) > sizeof(std::int64_t)) {
        check_corner_cut(std::int64_t{1} << 34);
        check_corner_cut((std::int64_t{1} << 32) + 1, true);
    }
    constexpr std::int64_t wide = std::int64_t{1} << 35;
    check_rectangle(wide, 10);
    check_rectangle(10, wide);
    check_rectangle(wide, wide);
    constexpr std::int64_t half_span = std::int64_t{1} << 62;
    const std::vector<PointI> tall{{0, -half_span}, {1, -half_span}, {1, half_span}, {0, half_span}};
    assert(sirkit::geo::convex_hull(tall) == tall);
#endif
}

} // namespace

int main() {
    point_operations();
    polygon_operations();
}
