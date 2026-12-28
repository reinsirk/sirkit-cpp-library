// SPDX-License-Identifier: CC0-1.0
#include "../Geometry/Polygon_Area_Bisectors.cpp"

#include <array>
#include <cassert>
#include <cmath>

int main()
{
    using Polygon = sirkit::PolygonAreaBisectors;
    const std::array<Polygon::Point, 4> rectangle{{{0, 0}, {6, 0}, {6, 8}, {0, 8}}};
    const Polygon cuts(rectangle);
    assert(cuts.size() == 4);

    const auto [a, b] = cuts.bisect({3, 2});
    const auto [ax, ay] = cuts.position(a);
    const auto [bx, by] = cuts.position(b);
    assert(std::abs(ax - 3) < 1e-12L && std::abs(bx - 3) < 1e-12L);
    assert(std::abs(std::abs(ay - by) - 8) < 1e-12L);

    const auto [shortest, longest] = cuts.length_range();
    assert(std::abs(shortest - 6) < 1e-12L);
    assert(std::abs(longest - 10) < 1e-12L);
}
