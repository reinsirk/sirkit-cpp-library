// SPDX-License-Identifier: CC0-1.0
#include "../String/Approximate_Tandem_Repeats.cpp"

#include <cassert>
#include <cstdint>
#include <numeric>
#include <vector>

int main()
{
    const auto exact = sirkit::adjacent_repeat_counts_by_period("ababab");
    assert((exact == std::vector{0, 0, 3, 0}));

    const std::vector<int> values{1, 2, 1, 3, 1, 2, 1};
    const auto counts = sirkit::adjacent_repeat_counts_by_period(values, 1);
    assert((counts == std::vector{0, 6, 4, 0}));
    const auto total = std::accumulate(counts.begin(), counts.end(), std::int64_t{0});
    assert(total == 10);
}
