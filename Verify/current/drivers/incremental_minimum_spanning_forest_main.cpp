// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#ifdef SKIP_RUNTIME_CHECKS
#include "Verify/current/common/unsigned_block_input.hpp"
#endif

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

int main()
{
#ifdef SKIP_RUNTIME_CHECKS
    VerifyUnsignedBlockInput input;
    const auto read = [&](std::span<std::uint32_t> fields) { return input.read(fields); };
#else
    const auto read = [](std::span<std::uint32_t> fields)
    {
        for (auto &field : fields)
        {
            if (!(verify_in >> field))
            {
                return false;
            }
        }
        return true;
    };
#endif
    std::array<std::uint32_t, 2> sizes;
    if (!read(sizes))
    {
        return 0;
    }
    const auto [n, m] = sizes;
    IncrementalMinimumSpanningForest forest(static_cast<int>(n));
    constexpr std::uint32_t batch_size = 2048;
    std::array<std::uint32_t, 3 * batch_size> records;
    for (std::uint32_t start = 0; start < m;)
    {
        const auto count = std::min(batch_size, m - start);
        if (!read(std::span(records).first(3 * count)))
        {
            return 0;
        }
        for (std::uint32_t j = 0; j < count; ++j)
        {
            const auto update = forest.add_edge(static_cast<int>(records[3 * j]),
                                                static_cast<int>(records[3 * j + 1]), records[3 * j + 2]);
            auto removed = -1;
            if (!update.selected)
            {
                removed = static_cast<int>(update.edge_id);
            }
            else if (update.removed_edge)
            {
                removed = static_cast<int>(*update.removed_edge);
            }
            verify_out << removed << (start + j + 1 == m ? '\n' : ' ');
        }
        start += count;
    }
}
