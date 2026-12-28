// SPDX-License-Identifier: CC0-1.0
#include "../Geometry/Convex_Polygon_Locator.cpp"

#include <cassert>
#include <vector>

int main()
{
    using sirkit::geo::Location;
    using sirkit::geo::PointI;
    const std::vector<PointI> polygon{{0, 0}, {4, 0}, {4, 3}, {0, 3}};
    const sirkit::geo::ConvexPolygonLocator locator(polygon);
    assert(locator.locate({2, 1}) == Location::Inside);
    assert(locator.locate({4, 1}) == Location::Boundary);
    assert(locator.locate({5, 1}) == Location::Outside);
    assert(sirkit::geo::is_convex_polygon(polygon));
    assert(!locator.empty() && locator.size() == 4 && locator.vertices() == polygon);

    const auto view = sirkit::geo::convex_polygon_view(polygon);
    const auto ends = view.tangents({6, 1}).value();
    assert(ends.clockwise == 2 && ends.counterclockwise == 1);
    const auto near = view.nearest({6, 1}).value();
    assert(near.point.x == 4 && near.point.y == 1 && near.distance == 2);
    const auto extremes = view.dot_extrema({1, 2}).value();
    assert(extremes.minimum == 0 && extremes.maximum == 10);
    assert(extremes.argmin == 0 && extremes.argmax == 2);
    const auto cross = view.cross_extrema({1, 2}).value();
    assert(cross.minimum == -8 && cross.maximum == 3);
    assert(cross.argmin == 1 && cross.argmax == 3);

    const auto cut = view.line_intersection(0, 1, 1);
    assert(cut.count == 2 && cut.first.x == 0 && cut.last.x == 4);
    assert(view.line_intersection({-1, 0}, {0, 0}).count == 2);
    assert(view.ray_intersection({2, 1}, {3, 1}).first.x == 2);
    assert(!view.segment_intersection({-1, 0}, {5, 0}).through_interior);
    assert(view.segment_intersection({-1, 1}, {5, 1}).through_interior);

    const auto opposite = view.edge_farthest_vertices();
    assert(opposite.size() == 4 && polygon[opposite[0]].y == 3);
    const auto pair = view.diameter().value();
    assert(pair.squared_distance == 25);
    const auto width = view.minimum_width().value();
    assert(width.width == 3 && width.edge % 2 == 0);
}
