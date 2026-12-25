// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/LIS_Statistics.cpp"
#include <cassert>
#include <cstddef>
#include <vector>

int main()
{
    const std::vector values{1, 4, 3, 2, 5};
    const auto [length, count] = sirkit::count_lis(values);
    assert(length == 3 && count == 3);
    const auto membership = sirkit::lis_membership(values);
    assert(membership.front() == sirkit::LISMembership::kAll);
    assert(membership[1] == sirkit::LISMembership::kSome);

    const auto [idx, cand] = sirkit::lis_candidates(values);
    assert(sirkit::lis_positions(values) == idx);
    assert((idx == std::vector<std::ptrdiff_t>{0, 1, 1, 1, 2}));
    assert((cand[1] == std::vector<std::size_t>{1, 2, 3}));

    // 各行の先頭を選ぶと、添字列が辞書順で最小のLISを復元できる。
    std::vector<std::size_t> first;
    for (const auto &row : cand)
    {
        first.push_back(row.front());
    }
    assert((first == std::vector<std::size_t>{0, 1, 4}));
}
