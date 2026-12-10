// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include "Verify/current/common/unsigned_block_input.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

int main()
{
    VerifyUnsignedBlockInput input;
    std::array<std::uint32_t, 2> dimensions{};
    if (!input.read(dimensions) || dimensions[0] == 0)
    {
        return 0;
    }
    const auto [n, q] = dimensions;
    const auto edge_values = 2 * (static_cast<std::size_t>(n) - 1);
    std::vector<std::uint32_t> fields(std::max(edge_values, static_cast<std::size_t>(n)));
    if (!input.read(std::span(fields).first(n)))
    {
        return 0;
    }
    const std::vector<std::int64_t> weights(fields.begin(), fields.begin() + n);
    if (!input.read(std::span(fields).first(edge_values)))
    {
        return 0;
    }
    std::vector<std::pair<int, int>> edges;
    edges.reserve(n - 1);
    for (std::size_t i = 0; i < edge_values; i += 2)
    {
        edges.emplace_back(static_cast<int>(fields[i]), static_cast<int>(fields[i + 1]));
    }
    sirkit::DynamicTreeVertexSums sums(weights, edges);
    constexpr std::size_t kBatch = 1024;
    std::array<std::uint32_t, 3 * kBatch> operations;
    for (std::size_t remaining = q; remaining != 0;)
    {
        const auto count = std::min(kBatch, remaining);
        const auto block = std::span(operations).first(3 * count);
        if (!input.read(block))
        {
            return 0;
        }
        for (std::size_t i = 0; i < block.size(); i += 3)
        {
            const auto u = static_cast<int>(block[i + 1]);
            if (block[i] == 0)
            {
                sums.add_weight(u, block[i + 2]);
            }
            else
            {
                verify_out << *sums.path_sum(u, static_cast<int>(block[i + 2])) << '\n';
            }
        }
        remaining -= count;
    }
}
