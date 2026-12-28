// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <vector>

int main()
{
    int height{}, width{}, k{};
    verify_in >> height >> width >> k;
    std::vector<SparseGridComponents::Cell> obstacles(k);
    for (auto &cell : obstacles)
    {
        verify_in >> cell.row >> cell.column;
        --cell.row;
        --cell.column;
    }
    const SparseGridComponents grid(height, width, obstacles);
    verify_out << (grid.same(0, 0, height - 1, width - 1) ? "Yes\n" : "No\n");
}
