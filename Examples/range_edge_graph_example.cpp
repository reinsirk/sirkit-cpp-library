// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Range_Edge_Graph.cpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main()
{
    sirkit::RangeEdgeGraph graph(5);
    const std::array<std::int64_t, 5> departure{3, 1, 0, 0, 0};
    const std::array<std::int64_t, 5> arrival{0, 0, 2, 6, 4};
    const auto layer = graph.add_layer(departure, arrival);
    graph.add_range_edge(0, 2, 2, 5, 10, layer);
    graph.add_range_edge(0, 2, 3, 5, 5, layer);
    graph.add_edge(3, 1, 2);

    const auto distance = graph.shortest_distances(0);
    assert(distance[3] == 14 && distance[1] == 16);
    for (int v = 0; v < graph.size(); ++v)
    {
        std::cout << distance[v] << (v + 1 == graph.size() ? '\n' : ' ');
    }
    // 0 16 15 14 12
}
