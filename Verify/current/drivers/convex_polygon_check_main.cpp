// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstdint>
#include <vector>

int main()
{
    std::vector<sirkit::geo::Point<std::int32_t, std::int64_t>> vertices(4);
    for (auto &p : vertices)
    {
        verify_in >> p.x >> p.y;
    }
    verify_out << (sirkit::geo::is_convex_polygon(vertices) ? "Yes\n" : "No\n");
}
