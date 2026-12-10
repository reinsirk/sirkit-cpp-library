// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include "Verify/current/common/unsigned_block_input.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    VerifyUnsignedBlockInput input;
    std::array<std::uint32_t, 2> dimensions{};
    if (!input.read(dimensions))
    {
        return 0;
    }
    const auto [n, q] = dimensions;
    std::vector<std::uint32_t> fields(n);
    if (!input.read(fields))
    {
        return 0;
    }
    using Matrix = sirkit::WeightedWaveletMatrix<>;
    const auto build = [&fields]
    {
        const std::vector<std::int64_t> values(fields.begin(), fields.end());
        return Matrix(values, values);
    };
    const auto matrix = build();
    fields.resize(3 * static_cast<std::size_t>(q));
    if (!input.read(fields))
    {
        return 0;
    }
    const auto answer = [&](std::size_t i)
    {
        return matrix.count_sum_less_equal(fields[3 * i], fields[3 * i + 1], fields[3 * i + 2]);
    };

    // 上限値が近い照会を続けて処理し、行列内で参照する位置を近づける。
    constexpr unsigned kBucketShift = 23;
    constexpr std::size_t kBucketCount = (1'000'000'000U >> kBucketShift) + 1;
    std::array<std::uint32_t, kBucketCount> buckets{};
    for (std::size_t i = 0; i < q; ++i)
    {
        ++buckets[fields[3 * i + 2] >> kBucketShift];
    }
    const auto used_buckets = std::count_if(buckets.begin(), buckets.end(), [](auto count) { return count != 0; });
    if (n < 16'384 || q < 16'384 || used_buckets < 4)
    {
        for (std::size_t i = 0; i < q; ++i)
        {
            const auto [count, sum] = answer(i);
            verify_out << count << ' ' << sum << '\n';
        }
        return 0;
    }

    std::uint32_t offset = 0;
    for (auto &count : buckets)
    {
        offset += std::exchange(count, offset);
    }
    std::vector<std::uint32_t> order(q);
    for (std::uint32_t i = 0; i < q; ++i)
    {
        order[buckets[fields[3 * i + 2] >> kBucketShift]++] = i;
    }
    std::vector<Matrix::CountSum> results(q);
    for (const auto i : order)
    {
        results[i] = answer(i);
    }
    for (const auto &[count, sum] : results)
    {
        verify_out << count << ' ' << sum << '\n';
    }
}
