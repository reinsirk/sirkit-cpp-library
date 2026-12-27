// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <vector>

int main()
{
    std::size_t h{}, w{};
    verify_in >> h >> w;
    std::vector<std::vector<int>> masks(h, std::vector<int>(w));
    for (auto &row : masks)
    {
        for (int &mask : row)
        {
            char cell{};
            verify_in >> cell;
            mask = cell == '?' ? 7 : 1 << (cell - '1');
        }
    }
    verify_out << sirkit::count_grid_list_colorings(masks, 998244353) << '\n';
}
