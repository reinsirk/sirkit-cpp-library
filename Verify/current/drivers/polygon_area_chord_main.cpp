// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstdlib>
#include <vector>

int main()
{
    int n = 0;
    if (!(verify_in >> n))
    {
        return 0;
    }
    std::vector<sirkit::PolygonChordMoments::Point> points(n);
    for (auto &[x, y] : points)
    {
        verify_in >> x >> y;
    }
    const sirkit::PolygonChordMoments polygon(points);
    const auto chord = polygon.closest_area_chord(1, 4).value();
    verify_out << std::abs(polygon.total().signed_area2 - 4 * chord.signed_area2) << '\n';
}
