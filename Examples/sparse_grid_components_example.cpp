// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Sparse_Grid_Components.cpp"
#include <cassert>
#include <iostream>
#include <vector>

int main()
{
    using Grid = sirkit::SparseGridComponents;
    const std::vector<Grid::Cell> walls{{0, 1}, {1, 0}};
    const Grid grid(3, 4, walls);
    assert(grid.component_count() == 2);
    assert(grid.component(1, 0) == -1);
    assert(!grid.same(0, 0, 2, 3));
    std::cout << grid.component_size(grid.component(2, 3)) << '\n'; // 9

    const Grid diagonal(3, 4, walls, true);
    assert(diagonal.same(0, 0, 2, 3));
    std::cout << diagonal.component_size(0) << '\n'; // 10
}
