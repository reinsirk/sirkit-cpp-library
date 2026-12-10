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
    VerifyUnsignedBlockInput input;
    std::array<std::uint32_t, 2> dimensions{};
    if (!input.read(dimensions) || dimensions[1] == 0)
    {
        return 0;
    }
    const auto [n, q] = dimensions;
    std::vector<std::uint32_t> fields(n);
    if (!input.read(fields))
    {
        return 0;
    }
    const std::vector<std::int64_t> values(fields.begin(), fields.end());
    constexpr std::size_t kBatch = 1024;
    // 短い列なら前処理を繰り返す費用が小さいので、照会をまとめて出力する。
    const bool emit_by_batch = n <= 32;
    std::array<std::uint32_t, 2 * kBatch> buffer;
    std::vector<sirkit::DistinctCountQuery> queries;
    queries.reserve(emit_by_batch ? std::min<std::size_t>(q, kBatch) : q);
    const auto emit = [&]
    {
        for (const auto count : sirkit::offline_distinct_count(values, queries))
        {
            verify_out << count << '\n';
        }
    };
    for (std::size_t remaining = q; remaining != 0;)
    {
        const auto count = std::min(kBatch, remaining);
        const auto block = std::span(buffer).first(2 * count);
        if (!input.read(block))
        {
            return 0;
        }
        for (std::size_t i = 0; i < block.size(); i += 2)
        {
            queries.push_back({block[i], block[i + 1]});
        }
        if (emit_by_batch)
        {
            emit();
            queries.clear();
        }
        remaining -= count;
    }
    if (!emit_by_batch)
    {
        emit();
    }
}
