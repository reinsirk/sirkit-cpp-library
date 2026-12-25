// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Subset_Sum.cpp"
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    const std::vector<std::size_t> values{2, 4, 9};
    const auto chosen = sirkit::subset_sum(values, 11);
    assert((chosen == std::vector<std::size_t>{0, 2}));

    const std::array<std::int64_t, 4> weights{5, -2, 5, 3};
    const sirkit::MeetInMiddleSubsetSum sums(weights);
    assert(sums.count_exact(3) == 3);
    assert(sums.count_at_most(0) == 2);
    const auto best = sums.select_max_at_most(4);
    assert(best && best->sum == 3);
}
