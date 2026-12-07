// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>
#include "Verify/current/common/fast_io.hpp"

int main() {
    int n{}, q{};
    if (!(verify_in >> n)) return 0;
    verify_in >> q;
    std::vector<std::int64_t> weights(static_cast<std::size_t>(n));
    for (auto& value : weights) verify_in >> value;
    sirkit::OfflineDynamicConnectivity graph(weights);
    graph.reserve_edges(static_cast<std::size_t>(q) / 2 + 1);
    {
        sirkit::HashMap<std::uint64_t, std::size_t> edges(static_cast<std::size_t>(q) / 3);
        for (int i = 0; i < q; ++i) {
            int type{}, u{};
            verify_in >> type; verify_in >> u;
            if (type < 2) {
                int v{}; verify_in >> v;
                const auto [a, b] = std::minmax(u, v);
                const auto endpoints = (static_cast<std::uint64_t>(a) << 32) | static_cast<std::uint32_t>(b);
                if (type == 0) edges[endpoints] = graph.add_edge(u, v);
                else {
                    const auto edge = edges.find(endpoints);
                    graph.remove_edge(edge->second);
                    edges.erase(edge, false);
                }
            } else if (type == 2) {
                std::int64_t delta{}; verify_in >> delta; graph.add_vertex(u, delta);
            } else graph.query_component_sum(u);
        }
    }
    for (const auto answer : graph.solve()) verify_out << answer << '\n';
}
