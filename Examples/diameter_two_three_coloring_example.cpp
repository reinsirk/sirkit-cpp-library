// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Diameter_Two_Three_Coloring.cpp"

#include <array>
#include <cassert>
#include <utility>
#include <vector>

int main()
{
    const std::vector<std::pair<int, int>> edges{{0, 1}, {1, 2}, {2, 0}};
    const auto any = sirkit::three_coloring_diameter_two(3, edges);
    assert(any);
    for (auto [u, v] : edges) assert((*any)[u] != (*any)[v]);

    // 頂点0を色2に固定し、頂点1には色0か2を許す。頂点2にはどの色も使える。
    const std::array allowed{0b100, 0b101, 0b111};
    const auto colors = sirkit::three_coloring_diameter_two(3, edges, allowed);
    assert(colors && *colors == std::vector<int>({2, 0, 1}));

    // 全頂点で色0と1しか使えないと、三角形を塗り分けられない。
    const std::array two_colors{0b011, 0b011, 0b011};
    assert(!sirkit::three_coloring_diameter_two(3, edges, two_colors));
}
