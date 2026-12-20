// SPDX-License-Identifier: CC0-1.0
#include "../Graph/General_B_Matching.cpp"
#include <iostream>

int main() {
    std::vector<int> limits{2, 1, 1};
    std::vector<std::pair<int, int>> edges{{1, 2}, {0, 1}, {0, 2}};
    for (auto id : sirkit::general_b_matching(limits, edges))
        std::cout << id << '\n'; // 1, 2
}
