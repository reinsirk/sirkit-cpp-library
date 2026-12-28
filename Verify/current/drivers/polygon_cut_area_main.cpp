// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <vector>

int main()
{
    int n = 0;
    verify_in >> n;
    using Point = sirkit::PolygonChordMoments::Point;
    std::vector<Point> points(n);
    for (auto &[x, y] : points)
    {
        verify_in >> x >> y;
    }
    const sirkit::PolygonChordMoments polygon(points);
    int queries = 0;
    verify_in >> queries;
    verify_out.fixed(15);
    for (int i = 0; i < queries; ++i)
    {
        Point p, q;
        verify_in >> p.first >> p.second >> q.first >> q.second;
        verify_out << polygon.cut_area(p, q) << '\n';
    }
}
