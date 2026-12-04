// SPDX-License-Identifier: CC0-1.0
#include <cstdint>
#include <iostream>
#include <tuple>
#include <vector>

int main()
{
    int n, m, source;
    if (!(std::cin >> n >> m >> source))
        return 0;
    std::vector<std::tuple<int, int, std::int64_t>> edges(m);
    for (auto &[u, v, weight] : edges)
        std::cin >> u >> v >> weight;
    std::vector<std::int64_t> distances;
    sirkit::DijkstraUndirected(n, edges, distances, source);
    for (const auto value : distances)
        std::cout << (value == sirkit::kInf ? -1 : value) << '\n';
}
