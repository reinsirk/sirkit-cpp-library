// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/LIS.cpp"
#include <cassert>
#include <cstddef>
#include <iostream>
#include <vector>

int main()
{
    const std::vector<int> a{3, 1, 2, 2, 4, 0};
    for (auto length : sirkit::LIS<true>(a))
    {
        std::cout << length << ' '; // 1 1 2 2 3 3
    }
    std::cout << '\n';
    for (auto length : sirkit::LISEndingLengths(a))
    {
        std::cout << length << ' '; // 1 1 2 2 3 1
    }
    std::cout << '\n' << sirkit::LISLength(a) << ' ' << sirkit::LISLength<false>(a) << '\n'; // 3 4
    for (auto i : sirkit::LISIndices(a))
    {
        std::cout << i << ' '; // 1 2 4 または 1 3 4
    }
    std::cout << '\n';
    for (int value : sirkit::LISSequence<false>(a))
    {
        std::cout << value << ' '; // 1 2 2 4
    }
    std::cout << '\n';

    // 狭義のLISは値にするとどちらも {1, 2, 4}。2の添字が異なる。
    const auto [idx, cand] = sirkit::lis_candidates(a);
    const auto [length, count] = sirkit::count_lis(a);
    assert(length == 3 && count == 2);
    assert((idx == std::vector<std::ptrdiff_t>{-1, 0, 1, 1, 2, -1}));
    assert((cand == std::vector<std::vector<std::size_t>>{{1}, {2, 3}, {4}}));
    assert(sirkit::lis_positions(a) == idx);
    const auto membership = sirkit::lis_membership(a);
    assert(membership[1] == sirkit::LISMembership::kAll);
    assert(membership[2] == sirkit::LISMembership::kSome);
    assert(membership[5] == sirkit::LISMembership::kNone);
}
