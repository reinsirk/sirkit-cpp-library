// SPDX-License-Identifier: CC0-1.0
#include "../String/Inverse_Manacher.cpp"

#include <array>
#include <cassert>
#include <vector>

int main()
{
    const std::array odd{1, 1, 1};
    const std::array even{0, 0, 0};

    // 奇数長だけ指定すると、隣り合う位置は同じ値でもよい。
    assert(sirkit::inverse_manacher(odd) == std::vector<int>({0, 0, 1}));
    // 偶数長だけ指定すると、両端は同じ値でもよい。
    assert(sirkit::inverse_manacher({}, even) == std::vector<int>({0, 1, 0}));
    assert(sirkit::inverse_manacher(odd, even) == std::vector<int>({0, 1, 2}));

    // 両方の隣接対が等しければ、長さ3の回文ができる。
    const std::array equal{0, 1, 1};
    assert(!sirkit::inverse_manacher(odd, equal));
    assert(sirkit::inverse_manacher({}) == std::vector<int>{});
}
