// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Incremental_APSP.cpp"

#include <algorithm>
#include <array>
#include <cassert>

int main()
{
    const std::array edges{sirkit::IncrementalAPSPEdge{0, 1, 4}};
    sirkit::IncrementalAPSP paths(3, edges);
    assert(!paths.distance(0, 2));
    paths.add_edge(1, 2, 8);
    assert(paths.distance(0, 2) == 12);
    paths.add_edge(0, 1, 2);
    assert(paths.distance(0, 2) == 10);
    assert(!paths.distance(2, 0));

    // 正の重みの無向グラフで、どの最短路にも使えない辺を数える。
    // 0 と 2 の間では、重み 5 の直通辺も、頂点 1 を通る道も最短。
    using Edge = sirkit::IncrementalAPSPEdge;
    const std::array roads{Edge{0, 1, 2}, Edge{1, 2, 3}, Edge{0, 2, 5}, Edge{0, 2, 6}};
    const sirkit::IncrementalAPSP network(3, roads, true);
    const auto unused = std::ranges::count_if(roads, [&](const Edge &edge) {
        return network.distance(edge.from, edge.to).value() < edge.weight;
    });
    assert(unused == 1);
}
