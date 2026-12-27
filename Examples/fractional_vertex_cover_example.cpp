// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Fractional_Vertex_Cover.cpp"
#include <iostream>
#include <utility>
#include <vector>

int main()
{
    const std::vector<std::pair<int, int>> edges{{0, 1}, {1, 2}, {2, 0}};
    const auto solution = sirkit::minimum_fractional_vertex_cover(4, edges);
    std::cout << solution.twice_size << "/2\n"; // 3/2
    for (const int x : solution.twice_vertex)
    {
        std::cout << x << "/2 "; // 三角形は各1/2、孤立点は0/2
    }
    std::cout << '\n';
    for (const int y : solution.twice_edge)
    {
        std::cout << y << "/2 "; // 各辺1/2
    }
    std::cout << '\n';
    std::cout << sirkit::fractional_vertex_cover_twice_size(4, edges) << '\n'; // 3
}
