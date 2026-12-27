// SPDX-License-Identifier: CC0-1.0
#include "../Geometry/Polygon_Chord_Moments.cpp"

#include <array>
#include <cassert>
#include <utility>

int main()
{
    const std::array<sirkit::PolygonChordMoments::Point, 4> square{
        {{0, 0}, {6, 0}, {6, 6}, {0, 6}}};
    const sirkit::PolygonChordMoments polygon(square);
    assert(polygon.total().signed_area2 == 72);
    assert(polygon.total().centroid == (std::pair{3., 3.}));
    assert(polygon.slice(0, 2).centroid == (std::pair{4., 2.}));
    assert(!polygon.slice(0, 1).centroid);
    assert(polygon.slice_area2(0, 2) == 36);
    assert(polygon.cut_area({2, 0}, {2, 6}) == 12);
    assert(polygon.cut_area({2, 6}, {2, 0}) == 24);

    const std::array<sirkit::PolygonChordMoments::Point, 4> trapezoid{
        {{0, 0}, {3, 0}, {3, 1}, {0, 3}}};
    const sirkit::PolygonChordMoments pizza(trapezoid);
    const auto cut = pizza.closest_area_chord(1, 4).value();
    assert(cut.signed_area2 == 3);
    assert(pizza.slice_area2(cut.from, cut.to) * 4 == pizza.total().signed_area2);
}
