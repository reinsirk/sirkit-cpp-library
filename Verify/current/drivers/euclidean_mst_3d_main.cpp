// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <vector>

int main()
{
    std::size_t n{};
    verify_in >> n;
    std::vector<sirkit::EuclideanMstPoint3D> points(n);
    for (auto &p : points)
    {
        verify_in >> p.x >> p.y;
        p.z = 0;
    }
    for (const auto &edge : sirkit::euclidean_mst_3d(points))
    {
        verify_out << edge.from << ' ' << edge.to << '\n';
    }
}
