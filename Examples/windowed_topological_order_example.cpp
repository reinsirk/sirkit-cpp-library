// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Windowed_Topological_Order.cpp"

#include <cassert>
#include <utility>
#include <vector>

int main()
{
    const sirkit::Graph graph{{2}, {2}, {3}, {}};
    std::vector<std::pair<int, int>> windows{{1, 4}, {0, 4}, {0, 4}, {3, 4}};
    const auto result = sirkit::windowed_topological_order(graph, windows);
    assert(result);
    assert((result->order == std::vector{1, 0, 2, 3}));
    assert(result->position[0] == 1);
    assert(result->position[2] < result->position[3]);

    windows[1] = {1, 4};
    assert(!sirkit::windowed_topological_order(graph, windows));
}
