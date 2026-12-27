// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

int main()
{
    using Point = sirkit::geo::Point<std::int64_t, std::int64_t>;
    int n = 0;
    if (!(verify_in >> n))
    {
        return 0;
    }
    std::vector<Point> vertices(n);
    for (auto &p : vertices)
    {
        verify_in >> p.x >> p.y;
    }
    Point s, t;
    verify_in >> s.x >> s.y >> t.x >> t.y;
    const auto polygon = sirkit::geo::convex_polygon_view(vertices);
    verify_out.fixed(14);
    if (!polygon.segment_intersection(s, t).through_interior)
    {
        verify_out << s.dist(t) << '\n';
        return 0;
    }

    const auto from = polygon.tangents(s).value();
    const auto to = polygon.tangents(t).value();
    std::vector<long double> prefix(n + 1);
    for (int i = 0; i < n; ++i)
    {
        prefix[i + 1] = prefix[i] + vertices[i].dist(vertices[i + 1 == n ? 0 : i + 1]);
    }
    auto answer = std::numeric_limits<long double>::infinity();
    for (const auto i : {from.clockwise, from.counterclockwise})
    {
        for (const auto j : {to.clockwise, to.counterclockwise})
        {
            const auto arc = std::abs(prefix[i] - prefix[j]);
            const auto detour = std::min(arc, prefix.back() - arc);
            answer = std::min(answer, s.dist(vertices[i]) + detour + vertices[j].dist(t));
        }
    }
    verify_out << answer << '\n';
}
