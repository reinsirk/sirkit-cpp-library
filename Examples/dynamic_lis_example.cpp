// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Dynamic_LIS.cpp"
#include <cassert>
#include <iostream>
#include <vector>

int main()
{
    // 初期列は長さ4。後で1つ挿入するので、上限に5を指定する。
    sirkit::DynamicLIS seq(std::vector{3, 1, 4, 4}, 5);
    assert(!seq.empty() && seq.capacity() == 5 && seq.length() == 2);
    seq.insert(2, 2);                  // 3 1 2 4 4
    std::cout << seq.length() << '\n'; // 3
    seq.set(4, 5);                     // 3 1 2 4 5
    std::cout << seq.length() << '\n'; // 4
    seq.erase(1);                      // 3 2 4 5
    std::cout << seq.length() << '\n'; // 3
    assert(seq.size() == 4 && seq.get(1) == 2);
    assert((seq.values() == std::vector{3, 2, 4, 5}));

    sirkit::DynamicLIS<int> empty(3);
    empty.insert(0, 10);
    empty.insert(0, 10);
    assert(empty.length() == 1); // 同じ値は続けて選べない。
}
