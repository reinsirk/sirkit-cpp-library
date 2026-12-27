// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <vector>

int main()
{
    int n = 0;
    verify_in >> n;
    std::vector<sirkit::PolygonAreaBisectors::Point> points(n);
    for (auto &[x, y] : points)
    {
        verify_in >> x >> y;
    }
    const sirkit::PolygonAreaBisectors polygon(points);
    const auto [shortest, longest] = polygon.length_range();
    verify_out.fixed(15) << shortest << '\n' << longest << '\n';
}
