// SPDX-License-Identifier: CC0-1.0
#include "../DataStructure/Range_Assign_Divide_Sum.cpp"
#include <cstdint>
#include <iostream>
#include <vector>

int main()
{
    // 支店ごとに3個ずつ箱詰めする。支店をまたいで余りは合わせない。
    const std::vector<std::int64_t> stock{8, 5, 6, 4};
    sirkit::RangeAssignDivideSum boxes(stock);
    boxes.divide(0, boxes.size(), 3);
    std::cout << boxes.sum(0, boxes.size()) << '\n'; // 6

    // 2番目と3番目の支店だけ、箱数をそれぞれ5に変更する。
    boxes.assign(1, 3, 5);
    std::cout << boxes.sum(0, 3) << '\n'; // 12
    std::cout << boxes.get(3) << '\n';    // 1
    for (auto count : boxes.values())
    {
        std::cout << count << '\n'; // 順に2, 5, 5, 1
    }
}
