// SPDX-License-Identifier: CC0-1.0
#include "../DataStructure/Offline_Range_Count_Sum.cpp"

#include <cassert>
#include <cstdint>
#include <vector>

int main()
{
    const std::vector<std::int32_t> values{-2, 5, 3, 3, 8};
    const std::vector<sirkit::RangeUpperBoundQuery<>> queries{
        {0, 4, 3}, {1, 5, 5}, {2, 2, 3}, {0, 5, -1}};
    const auto answers = sirkit::offline_range_count_sum_leq(values, queries);
    const std::vector<sirkit::RangeCountSum> expected{{3, 4}, {3, 11}, {0, 0}, {1, -2}};
    assert(answers == expected);
}
