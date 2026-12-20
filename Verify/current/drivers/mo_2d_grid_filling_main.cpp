// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <vector>

int main()
{
    int h{}, w{}, n{}, x{}, y{};
    verify_in >> h >> w >> n >> x >> y;
    std::vector<int> grid(h * w), outside(n + 1);
    int distinct = 0;
    for (int &value : grid)
    {
        verify_in >> value;
        if (++outside[value] == 1) ++distinct;
    }

    Mo2D mo(h, w);
    for (int i = 0; i + x <= h; ++i)
        for (int j = 0; j + y <= w; ++j)
            mo.add_query(i, j, i + x, j + y);

    std::vector<int> answers(mo.query_count());
    // 塗りつぶした領域が広がると、外側に残る個数は減る。
    mo.run([&](int i, int j) { distinct -= --outside[grid[i * w + j]] == 0; },
           [&](int i, int j) { distinct += ++outside[grid[i * w + j]] == 1; },
           [&](std::size_t id) { answers[id] = distinct; }, 1, 1);
    for (std::size_t id = 0; id < answers.size(); ++id)
        verify_out << answers[id] << ((id + 1) % (w - y + 1) ? ' ' : '\n');
}
