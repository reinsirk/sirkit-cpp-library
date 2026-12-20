// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Mo_2D.cpp"
#include <cstddef>
#include <iostream>
#include <vector>

int main()
{
    const int grid[2][3] = {{1, 2, 1}, {2, 3, 3}};
    sirkit::Mo2D mo(2, 3);
    mo.add_query(0, 0, 2, 2);
    mo.add_query(1, 1, 2, 3);
    mo.add_query(0, 1, 0, 3);

    int freq[4]{}, distinct = 0;
    std::vector<int> result(mo.query_count());
    mo.run([&](int i, int j) { if (++freq[grid[i][j]] == 1) ++distinct; },
           [&](int i, int j) { if (--freq[grid[i][j]] == 0) --distinct; },
           [&](std::size_t id) { result[id] = distinct; });
    for (int count : result) std::cout << count << '\n';
}
