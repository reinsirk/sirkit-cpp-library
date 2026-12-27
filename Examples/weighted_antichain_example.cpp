// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Weighted_Antichain.cpp"
#include <cstdint>
#include <iostream>
#include <utility>
#include <vector>

int main()
{
    const std::vector<std::int64_t> weights{3, 6, 2, 7, -1, 10};
    const std::vector<std::pair<int, int>> edges{{0, 1}, {1, 0}, {1, 4}, {2, 4}, {3, 4}, {4, 5}};
    const auto result = sirkit::maximum_weight_antichain(weights, edges);
    std::cout << result.weight << '\n'; // 15
    for (int v : result.vertices)
    {
        std::cout << v << '\n'; // 1, 2, 3
    }
}
