// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/unsigned_batch_io.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <ranges>

int main()
{
    unsigned n, q;
    if (std::scanf("%u%u", &n, &q) != 2)
    {
        return 0;
    }
    auto values = std::make_unique_for_overwrite<std::uint32_t[]>(n + 3 * q);
    auto *triples = values.get() + n;
    if (!verify_unsigned_batch::read_values({values.get(), n + 3 * q}))
    {
        return 0;
    }
    const auto queries = std::views::iota(std::uint32_t{}, q) |
                         std::views::transform(
                             [&](std::uint32_t i)
                             {
                                 return sirkit::RangeUpperBoundQuery<std::uint32_t>{
                                     triples[3 * i], triples[3 * i + 1], triples[3 * i + 2]};
                             });
    const auto answers = sirkit::offline_range_count_sum_leq({values.get(), n}, queries);

    // N <= 500000、値 <= 10^9 なので、個数は6桁、和は15桁以内。
    static constexpr verify_unsigned_batch::DecimalChunks digits;
    constexpr std::size_t kBlock = 128 * 1024;
    auto buffer = std::make_unique_for_overwrite<char[]>(kBlock + 32);
    char *out = buffer.get();
    const auto flush = [&]
    {
        const auto size = static_cast<std::size_t>(out - buffer.get());
        out = buffer.get();
        return std::fwrite(out, 1, size, stdout) == size;
    };
    for (const auto [count, sum] : answers)
    {
        if (out >= buffer.get() + kBlock && !flush())
        {
            return 1;
        }
        out = digits.small(out, count);
        *out++ = ' ';
        out = digits.large(out, static_cast<std::uint64_t>(sum));
        *out++ = '\n';
    }
    return flush() ? 0 : 1;
}
