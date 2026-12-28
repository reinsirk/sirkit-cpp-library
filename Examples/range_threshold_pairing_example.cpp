// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Range_Threshold_Pairing.cpp"

#include <array>
#include <cassert>
#include <utility>
#include <vector>

int main()
{
    const std::array a{1, 2, 3, 4, 7, 8};
    const auto doubled = [](int x, int y)
    {
        return 2 * x <= y;
    };
    const sirkit::RangeThresholdPairing pairing(a, doubled);
    assert(pairing.size() == 6);
    assert(pairing.max_pairs(0, 6) == 3);
    assert(pairing.max_pairs(1, 5) == 2);
    const std::vector<std::pair<int, int>> expected{{1, 3}, {2, 4}};
    assert(pairing.pairs(1, 5) == expected);

    const std::array first{1, 3, 4, 5, 6, 6};
    const sirkit::RangeThresholdPairing by_index(first);
    assert(by_index.pairs(1, 5) == expected);
    assert(by_index.max_pairs(4, 6) == 0);
}
