// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Capped_Range_LIS.cpp"
#include <cassert>
#include <iostream>
#include <vector>

int main()
{
    const std::vector a{1, 2, 2, 3, 5};
    sirkit::CappedRangeLIS seq(a, 3);
    assert(seq.size() == 5 && !seq.empty() && seq.limit() == 3);
    std::cout << seq.length() << '\n';     // 3。実際の長さ4を上限で切る。
    std::cout << seq.length(1, 4) << '\n'; // 2。2, 3を選べる。
    const auto view = seq.values();
    seq.set(2, 1); // 1, 2, 1, 3, 5
    assert(seq.get(2) == 1 && view[2] == 1);
    std::cout << seq.length(0, 3) << '\n'; // 2
    seq.set(1, 1);
    std::cout << seq.length(0, 3) << '\n'; // 1
    sirkit::CappedRangeLIS<int, false> weak(a, 3);
    std::cout << weak.length(1, 4) << '\n'; // 3。2, 2, 3を選べる。
}
