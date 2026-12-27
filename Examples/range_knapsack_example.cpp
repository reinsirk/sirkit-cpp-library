// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Range_Knapsack.cpp"
#include <iostream>
#include <vector>

int main()
{
    const std::vector<sirkit::RangeKnapsackItem> items{{2, 5}, {3, 8}, {1, 4}, {0, 2}};
    const std::vector<sirkit::RangeKnapsackQuery> queries{
        {0, 3, 3}, // 重さ2と1の品物で価値9
        {1, 4, 3}, // 重さ3と0の品物で価値10
        {2, 4, 0}  // 重さ0の品物だけで価値2
    };
    for (const auto value : sirkit::range_knapsack(items, queries))
    {
        std::cout << value << '\n';
    }
}
