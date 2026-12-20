// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Wide_Prefix_Sum.cpp
// 参考（多分木の累積和）: https://en.algorithmica.org/hpc/data-structures/segment-trees/
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/wide_prefix_sum.md
//
// API一覧
// WidePrefixSum<T>(n または vector<T>): 32/64ビット整数。n個の0または初期列からO(n+1)で構築。
// size(): 要素数。add(i,x): 0始まりの点加算。prefix(r): [0,r) の和。sum(l,r): [l,r) の和。
// 更新と照会はO(log(n+1))。加算は型幅で周回。64バイト単位の多分木を使う。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <array>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <type_traits>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_WIDE_PREFIX_SUM_DEFINED
#define SIRKIT_WIDE_PREFIX_SUM_DEFINED

template<class T>
class WidePrefixSum
{
    static_assert(std::is_integral_v<T> && (sizeof(T) == 4 || sizeof(T) == 8));
    using U = std::make_unsigned_t<T>;
    static constexpr std::size_t width = 64 / sizeof(T);
    struct alignas(64) Block { U sums[width]{}; };
    static constexpr auto masks = [] {
        std::array<Block, width> table{};
        for (std::size_t i = 0; i < width; ++i)
            for (std::size_t j = i + 1; j < width; ++j) table[i].sums[j] = ~U{};
        return table;
    }();

    std::size_t n_;
    std::vector<Block> blocks_;

    U prefix_unchecked(std::size_t r) const
    {
        U result = 0;
        std::size_t offset = 0, last = n_;
        while (r)
        {
            result += blocks_[offset + r / width].sums[r % width];
            r /= width;
            last /= width;
            offset += last + 1;
        }
        return result;
    }

public:
    explicit WidePrefixSum(std::size_t n) : n_(n)
    {
        std::size_t count = 0;
        do
        {
            n /= width;
            count += n + 1;
        } while (n);
        blocks_.resize(count);
    }

    explicit WidePrefixSum(const std::vector<T> &a) : WidePrefixSum(a.size())
    {
        // Each level stores exclusive prefix sums of consecutive child totals.
        std::vector<U> totals(a.begin(), a.end());
        std::size_t offset = 0, size = n_;
        while (size)
        {
            for (std::size_t b = 0; b <= size / width; ++b)
            {
                U sum = 0;
                for (std::size_t j = 0; j < width; ++j)
                {
                    blocks_[offset + b].sums[j] = sum;
                    const auto i = b * width + j;
                    if (i < size) sum += totals[i];
                }
                totals[b] = sum;
            }
            size /= width;
            offset += size + 1;
        }
    }

    std::size_t size() const { return blocks_.empty() ? 0 : n_; }

    void add(std::size_t i, T x)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= size()) throw std::out_of_range("WidePrefixSum::add");
#endif
        std::size_t offset = 0, last = n_;
        do
        {
            auto &block = blocks_[offset + i / width];
            const auto &mask = masks[i % width];
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__SSE2__) || defined(__ARM_NEON))
            typedef U Pack __attribute__((vector_size(64)));
            Pack values, enabled;
            std::memcpy(&values, block.sums, 64);
            std::memcpy(&enabled, mask.sums, 64);
            values += enabled & static_cast<U>(x);
            std::memcpy(block.sums, &values, 64);
#else
            for (std::size_t j = 0; j < width; ++j)
                block.sums[j] += static_cast<U>(x) & mask.sums[j];
#endif
            i /= width;
            last /= width;
            offset += last + 1;
        } while (last);
    }

    T prefix(std::size_t r) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (r > size()) throw std::out_of_range("WidePrefixSum::prefix");
#endif
        return static_cast<T>(prefix_unchecked(r));
    }

    T sum(std::size_t l, std::size_t r) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (l > r || r > size()) throw std::out_of_range("WidePrefixSum::sum");
#endif
        return static_cast<T>(prefix_unchecked(r) - prefix_unchecked(l));
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
