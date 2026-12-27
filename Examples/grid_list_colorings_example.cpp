// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Grid_List_Colorings.cpp"
#include <iostream>
#include <vector>

int main()
{
    // 1, 2, 4 はそれぞれ色0, 1, 2に対応する。6なら色1と色2から選べる。
    std::vector<std::vector<int>> allowed{{1, 6, 3}, {6, 7, 4}};
    std::cout << sirkit::count_grid_list_colorings(allowed, 1000000007) << '\n'; // 8
    std::cout << sirkit::count_grid_list_colorings(allowed, 5) << '\n';          // 3

    allowed[0][1] = 1;                                                           // 左上とその右の色が同じになる。
    std::cout << sirkit::count_grid_list_colorings(allowed, 1000000007) << '\n'; // 0
}
