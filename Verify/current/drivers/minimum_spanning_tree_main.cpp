// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/unsigned_decimal_input.hpp"
#include "Verify/current/common/unsigned_decimal_line.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    VerifyUnsignedDecimalInput input;
    const int n = static_cast<int>(input.next<true>());
    const auto m = input.next<true>();
    std::vector<SpanningTreeEdge> edges;
    edges.reserve(m);
    for (std::size_t i = 0; i < m; ++i)
    {
        const int from = static_cast<int>(input.next<true>());
        const int to = static_cast<int>(input.next<true>());
        edges.push_back({from, to, input.next()});
    }
    const auto tree = minimum_spanning_forest(n, edges);
    std::uint64_t total = 0;
    for (auto id : tree) total += edges[id].weight;
    if (!verify_unsigned_line(1, [&](std::size_t) { return total; })) return 1;
    return !verify_unsigned_line(tree.size(), [&](std::size_t i) { return tree[i]; });
}
