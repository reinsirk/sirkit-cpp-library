// SPDX-License-Identifier: CC0-1.0
#include "../Geometry/Radius_Pairs.cpp"
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <utility>
#include <vector>

int main()
{
    // 距離5以内にある観測点の組を、入力順の番号で調べる。
    const std::vector<std::pair<std::int64_t, std::int64_t>> points{{-3, 0}, {0, 4}, {0, 4}, {8, 0}};
    for (const auto &[i, j] : sirkit::geo::radius_pairs(points, 5))
    {
        std::cout << i << ' ' << j << '\n'; // 順に 0 1、0 2、1 2
    }

    // 同じ座標の組を1つ見つけたら列挙を打ち切る。
    const auto stop = [](std::size_t i, std::size_t j)
    {
        std::cout << i << ' ' << j << '\n'; // 1 2
        return false;
    };
    const bool complete = sirkit::geo::for_each_radius_pair(points, 0, stop);
    std::cout << complete << '\n'; // 0
}
