// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Prefix_Sum.cpp"
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main()
{
    const std::array<std::int64_t, 4> values{3, -1, 4, 2};
    const sirkit::PrefixSum<std::int64_t> sums(values);
    std::cout << sums.prefix(2) << '\n'; // 2
    std::cout << sums.sum(1, 4) << '\n'; // 5

    sirkit::CumulativeSum2D<int> grid(3, 4);
    grid.add(0, 1, 5);
    grid.add(2, 3, 7);
    grid.build();
    assert(grid.query(0, 1, 3, 4) == 12);

    sirkit::CumulativeSum3D<int> cover(2, 2, 2);
    cover.imos(0, 0, 0, 2, 2, 2, 3);
    cover.build();
    assert(cover.imos_get(1, 1, 1) == 3);
}
