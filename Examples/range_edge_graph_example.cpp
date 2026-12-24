// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Range_Edge_Graph.cpp"
#include "../Graph/Dijkstra.cpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

int main()
{
    sirkit::RangeEdgeGraph graph(5);
    const std::array<std::int64_t, 5> departure{3, 1, 0, 0, 0};
    const std::array<std::int64_t, 5> arrival{0, 0, 2, 6, 4};
    const auto layer = graph.add_layer(departure, arrival);
    graph.add_range_edge(0, 2, 2, 5, 10, layer);
    graph.add_range_edge(0, 2, 3, 5, 5, layer);
    graph.add_edge(3, 1, 2);

    // 補助頂点まで含めて最短距離を求め、元の頂点の分だけ出力する。
    std::vector<std::int64_t> distance;
    sirkit::Dijkstra(graph.vertex_count(), graph.edges(), distance, 0);
    assert(distance[3] == 14 && distance[1] == 16);
    for (int v = 0; v < graph.size(); ++v)
    {
        std::cout << distance[v] << (v + 1 == graph.size() ? '\n' : ' ');
    }
    // 0 16 15 14 12
}
