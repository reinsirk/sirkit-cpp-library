// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Simple_Cycle_Counts.cpp"

#include <array>
#include <cassert>
#include <utility>
#include <vector>

int main()
{
    using Edge = std::pair<int, int>;
    const std::array edges{Edge{0, 1}, Edge{0, 1}, Edge{1, 2}, Edge{2, 0}};
    const auto counts = sirkit::simple_cycle_counts_by_length(3, edges);
    assert((counts == std::vector<int>{0, 0, 1, 2}));

    const auto parity = sirkit::simple_cycle_counts_by_length(3, edges, 2);
    assert((parity == std::vector<int>{0, 0, 1, 0}));
}
