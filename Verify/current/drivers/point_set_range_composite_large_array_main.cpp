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

namespace
{
constexpr std::uint32_t kMod = 998244353;

struct Affine
{
    std::uint32_t a, b;

    constexpr bool operator==(const Affine &) const noexcept = default;
};

constexpr Affine Compose(Affine left, Affine right) noexcept
{
    return {
        static_cast<std::uint32_t>(std::uint64_t{right.a} * left.a % kMod),
        static_cast<std::uint32_t>((std::uint64_t{right.a} * left.b + right.b) % kMod),
    };
}

constexpr Affine Identity() noexcept
{
    return {1, 0};
}

using Tree = SparseSegmentTree<Affine, Compose, Identity>;

template <bool Trimmed>
void ApplyOperations(Tree &data, std::span<const std::uint32_t> operations, std::uint32_t first,
                     std::uint32_t last)
{
    for (std::size_t i = 0; i < operations.size(); i += 4)
    {
        if (operations[i] == 0)
        {
            data.set(operations[i + 1] - first, {operations[i + 2], operations[i + 3]});
        }
        else
        {
            auto left = operations[i + 1], right = operations[i + 2];
            if constexpr (Trimmed)
            {
                left = std::clamp(left, first, last) - first;
                right = std::clamp(right, first, last) - first;
            }
            const auto fold = data.prod(left, right);
            verify_out << (std::uint64_t{fold.a} * operations[i + 3] + fold.b) % kMod << '\n';
        }
    }
}

std::pair<std::uint32_t, std::uint32_t> UpdateExtent(std::span<const std::uint32_t> operations,
                                                    std::uint32_t n)
{
    auto first = n;
    std::uint32_t last = 0;
    for (std::size_t i = 0; i < operations.size(); i += 4)
    {
        if (operations[i] == 0)
        {
            first = std::min(first, operations[i + 1]);
            last = std::max(last, operations[i + 1] + 1);
        }
    }
    return {std::min(first, last), last};
}
}

int main()
{
    VerifyUnsignedBlockInput input;
    std::array<std::uint32_t, 2> dimensions{};
    if (!input.read(dimensions))
    {
        return 0;
    }
    const auto [n, q] = dimensions;
    constexpr std::size_t kBatch = 1024;
    std::array<std::uint32_t, 4 * kBatch> buffer;
    const auto initial_count = std::min<std::size_t>(q, kBatch);
    const auto initial = std::span(buffer).first(4 * initial_count);
    if (!input.read(initial))
    {
        return 0;
    }
    const auto [initial_first, initial_last] = UpdateExtent(initial, n);
    if (n <= kBatch || q <= 4 * kBatch || initial_last - initial_first <= kBatch)
    {
        Tree data(n);
        ApplyOperations<false>(data, initial, 0, n);
        for (std::size_t remaining = q - initial_count; remaining != 0;)
        {
            const auto count = std::min(remaining, kBatch);
            const auto block = std::span(buffer).first(4 * count);
            if (!input.read(block))
            {
                return 0;
            }
            ApplyOperations<false>(data, block, 0, n);
            remaining -= count;
        }
        return 0;
    }
    std::vector<std::uint32_t> operations(4 * static_cast<std::size_t>(q));
    std::copy(initial.begin(), initial.end(), operations.begin());
    if (!input.read(std::span(operations).subspan(initial.size())))
    {
        return 0;
    }
    // 代入位置の外側は単位元のままなので、座標の間隔を保ったまま切り落とせる。
    const auto [first, last] = UpdateExtent(operations, n);
    Tree data(last - first);
    ApplyOperations<true>(data, operations, first, last);
}
