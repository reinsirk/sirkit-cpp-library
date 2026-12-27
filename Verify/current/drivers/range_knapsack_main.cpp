// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <vector>

int main()
{
    std::size_t n{};
    verify_in >> n;
    std::vector<sirkit::RangeKnapsackItem> items(n);
    for (auto &[weight, value] : items)
    {
        verify_in >> weight >> value;
    }
    std::size_t q{};
    verify_in >> q;
    std::vector<sirkit::RangeKnapsackQuery> queries(q);
    for (auto &[left, right, capacity] : queries)
    {
        verify_in >> left >> right >> capacity;
        --left;
    }
    for (const auto value : sirkit::range_knapsack(items, queries))
    {
        verify_out << value << '\n';
    }
}
