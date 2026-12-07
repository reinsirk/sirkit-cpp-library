// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include "Verify/current/common/unsigned_block_input.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

int main()
{
    constexpr std::uint32_t kMod = 998244353;
    VerifyUnsignedBlockInput input;
    std::array<std::uint32_t, 2> dimensions{};
    if (!input.read(dimensions))
    {
        return 0;
    }
    const auto [n, q] = dimensions;
    std::vector<std::uint32_t> sums(n);
    if (!input.read(sums))
    {
        return 0;
    }

    RangeParallelUnionFind uf(n);
    std::uint32_t answer = 0;
    const auto joined = [&](int keep, int absorbed)
    {
        const auto product = std::uint64_t{sums[keep]} * sums[absorbed];
        answer = static_cast<std::uint32_t>((answer + product) % kMod);
        sums[keep] += sums[absorbed];
        if (sums[keep] >= kMod)
        {
            sums[keep] -= kMod;
        }
    };
    constexpr std::size_t batch = 2048;
    std::array<std::uint32_t, 3 * batch> operations;
    for (std::size_t remaining = q; remaining != 0;)
    {
        const auto count = std::min(batch, remaining);
        const auto current = std::span(operations).first(3 * count);
        if (!input.read(current))
        {
            return 0;
        }
        for (std::size_t i = 0; i < current.size(); i += 3)
        {
            uf.merge_range(static_cast<int>(current[i + 1]), static_cast<int>(current[i + 2]),
                           static_cast<int>(current[i]), joined);
            verify_out << answer << '\n';
        }
        remaining -= count;
    }
}
