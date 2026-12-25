// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Subset_Sum_Table.cpp"
#include <array>
#include <cstddef>
#include <iostream>

int main()
{
    const std::array<std::size_t, 5> values{0, 3, 5, 3, 6};
    const sirkit::SubsetSumTable sums(values);
    std::cout << sums.total() << ' ' << sums.count() << '\n'; // 17 10
    std::cout << sums.reachable(4) << '\n';                  // 0
    if (const auto prefix = sums.first_prefix(6))
    {
        std::cout << *prefix << '\n'; // 4
    }
    if (const auto chosen = sums.restore(6))
    {
        for (const auto index : *chosen)
        {
            std::cout << index << '\n'; // 1, 3
        }
    }
}
