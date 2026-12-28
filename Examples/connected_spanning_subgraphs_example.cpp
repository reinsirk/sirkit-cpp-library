// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Connected_Spanning_Subgraphs.cpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <utility>

int main()
{
    const std::array edges{std::pair{0, 1}, std::pair{1, 2}, std::pair{2, 0}};
    const sirkit::ConnectedSpanningSubgraphs<> triangle(3, edges);
    std::cout << triangle.all(0b111) << '\n';       // 8
    std::cout << triangle.connected(0b111) << '\n'; // 4

    // 頂点 0 が孤立しても、1 と 2 の間の辺は自由に選べる。
    const auto distribution = triangle.component_distribution(0);
    std::cout << distribution[0b001] << '\n'; // 2

    // 平行辺を 1 本以上選び、自己辺を選ぶかどうかは自由。
    const std::array parallel{std::pair{0, 1}, std::pair{1, 0}, std::pair{1, 1}};
    const std::array<std::uint32_t, 3> weights{2, 3, 4};
    const sirkit::ConnectedSpanningSubgraphs<12> weighted(2, parallel, weights);
    std::cout << weighted.connected(0b11) << '\n'; // (2 + 3 + 2 * 3) * (1 + 4) % 12 = 7
}
