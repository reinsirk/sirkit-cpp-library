// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    using Point = sirkit::geo::Point<std::int64_t, std::int64_t>;
    int n;
    verify_in >> n;
    std::vector<Point> vertices(n);
    for (auto &p : vertices)
    {
        verify_in >> p.x >> p.y;
    }
    int m;
    verify_in >> m;
    std::vector<Point> translations(m);
    for (auto &p : translations)
    {
        verify_in >> p.x >> p.y;
    }
    const auto hull = sirkit::geo::convex_hull(std::move(translations));
    const auto shifts = sirkit::geo::convex_polygon_view(hull);
    std::vector<sirkit::HalfPlane> constraints;
    constraints.reserve(n);
    for (int i = 0; i < n; ++i)
    {
        const auto normal = (vertices[i] - vertices[i + 1 == n ? 0 : i + 1]).rotated90();
        constraints.push_back({normal.x, normal.y, normal.dot(vertices[i]) + shifts.dot_extrema(normal)->minimum});
    }
    const sirkit::HalfPlaneIndex index(constraints);
    int q;
    verify_in >> q;
    while (q-- != 0)
    {
        Point p;
        verify_in >> p.x >> p.y;
        verify_out << (index.contains({p.x, p.y}) ? "Yes\n" : "No\n");
    }
}
