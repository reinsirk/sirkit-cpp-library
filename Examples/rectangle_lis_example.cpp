// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Rectangle_LIS.cpp"
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    const std::array<std::int64_t, 7> values{6, 1, 4, 2, 2, 5, 8};
    const std::array<sirkit::RectangleLISQuery, 5> queries{{
        {1, 7, 2, 5}, // 4, 2, 2, 5 から 2, 5 を選ぶ。
        {1, 7},       // 値の制限を外すと 1, 2, 5, 8 を選べる。
        {3, 5, 2, 2}, // 等しい 2 を続けて選ぶことはできない。
        {2, 2},       // 添字の範囲が空。
        {0, 7, 5, 2}, // 値の範囲が空。
    }};
    const auto lengths = sirkit::rectangle_lis_lengths(values, queries);
    assert((lengths == std::vector<std::size_t>{2, 4, 1, 0, 0}));
}
