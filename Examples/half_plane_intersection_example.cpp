// SPDX-License-Identifier: CC0-1.0
#include "../Geometry/Half_Plane_Intersection.cpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <utility>

int main()
{
    const std::array planes{
        sirkit::HalfPlane{-1, 0, 0},
        sirkit::HalfPlane{0, -1, 0},
        sirkit::HalfPlane{1, 1, 3},
    };
    const auto triangle = sirkit::half_plane_intersection(planes, {-10, -10}, {10, 10});
    assert(triangle.size() == 3);

    using Point = std::pair<std::int64_t, std::int64_t>;
    const sirkit::HalfPlaneIndex index(planes);
    assert(index.contains({1, 2}) && !index.contains({2, 2}));
    assert((index.y_range(1) == Point{0, 2}));
    assert(!index.y_range(4));

    const std::array<Point, 4> a{{{0, 0}, {4, 0}, {4, 3}, {0, 3}}};
    const std::array<Point, 4> b{{{4, 1}, {6, 1}, {6, 4}, {4, 4}}};
    const auto common = sirkit::convex_polygon_intersection(a, b);
    assert(common.size() == 2); // (4,1) と (4,3) を結ぶ線分
    assert(common[0].first == 4 && common[1].first == 4);
}
