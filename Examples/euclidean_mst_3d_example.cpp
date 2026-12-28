// SPDX-License-Identifier: CC0-1.0
#include "../Geometry/Euclidean_MST_3D.cpp"
#include <array>
#include <cassert>
#include <cmath>

int main()
{
    using Point = sirkit::EuclideanMstPoint3D;
    const std::array points{Point{0, 0, 0}, Point{1, 2, 2}, Point{1, 2, 6}, Point{1, 2, 2}};
    const auto tree = sirkit::euclidean_mst_3d(points);
    assert(tree.size() == 3);
    assert(tree[0].from == 1 && tree[0].to == 3 && tree[0].distance_squared == 0);
    assert(tree[1].from == 0 && tree[1].to == 1 && tree[1].distance_squared == 9);
    assert(tree[2].from == 1 && tree[2].to == 2 && tree[2].distance_squared == 16);

    long double length = 0;
    for (const auto &edge : tree)
    {
        length += std::sqrt(static_cast<long double>(edge.distance_squared));
    }
    assert(length == 7);
}
