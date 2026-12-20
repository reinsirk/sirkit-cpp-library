// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Prime_Counting.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/prime_counting.md
//
// API一覧
// count_primes(n): n以下の素数の個数。n<2なら0。
// 異なる商 floor(n/i) をふるい、O(n^(3/4))時間・O(√n)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_COUNT_PRIMES_DEFINED
#define SIRKIT_COUNT_PRIMES_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline std::size_t prime_count_table_size(std::uint64_t root, std::size_t capacity)
{
    if (root >= capacity)
    {
        throw std::length_error("count_primes: table too large");
    }
    return static_cast<std::size_t>(root) + 1;
}
} // namespace detail

inline std::uint64_t count_primes(std::uint64_t n)
{
    if (n < 2)
    {
        return 0;
    }
    // 平方根の上界から整数Newton法を始める。
    auto root = std::uint64_t{1} << ((std::bit_width(n) + 1) / 2);
    for (;;)
    {
        const auto next = (root + n / root) / 2;
        if (next >= root)
        {
            break;
        }
        root = next;
    }
    // 2 は最後に加える。small[j] は 2j+1 以下に残る 3 以上の奇数の個数。
    const auto size = detail::prime_count_table_size((root - 1) / 2, std::vector<std::uint64_t>{}.max_size());
    std::vector<std::uint32_t> small(size), candidates(size - 1);
    std::vector<std::uint64_t> large(size);
    for (std::size_t j = 1; j < size; ++j)
    {
        const auto i = 2 * j + 1;
        small[j] = static_cast<std::uint32_t>(j);
        large[j] = (n / i - 1) / 2;
        candidates[j - 1] = static_cast<std::uint32_t>(i);
    }
    large[0] = (n - 1) / 2;
    std::size_t first = 0;
    while (first < candidates.size())
    {
        // 未消去の最小の候補 p は素数。添字 1 から先に更新し、以降は p より大きい候補だけを使う。
        const std::uint64_t p = candidates[first++];
        const auto below = small[p / 2 - 1];
        large[0] -= large[p / 2] - below;
        const auto square = p * p;
        const auto quotient = n / p;
        // n/p <= p² なら、i > p の商 n/i はすべて p² 未満。
        if (quotient <= square) continue;
        const auto last = quotient / p;
        for (auto j = first; j < candidates.size() && candidates[j] <= last; ++j)
        {
            const auto i = candidates[j];
            const auto index = i * p;
            const auto source = index <= root ? large[index / 2] : small[(quotient / i - 1) / 2];
            large[i / 2] -= source - below;
        }
        if (square > root) continue;

        // floor(v/p) を奇数に切り下げた値が同じ範囲をまとめて引く。
        auto end = size;
        for (auto j = (root / p - 1) / 2; j >= p / 2; --j)
        {
            const auto begin = (2 * j + 1) * p / 2;
            const auto removed = small[j] - below;
            for (auto k = begin; k < end; ++k) small[k] -= removed;
            end = begin;
        }
        // 小さい表で個数が増えない添字は消去済み。今後の参照先 i*q にもならない。
        auto write = static_cast<std::size_t>(std::lower_bound(candidates.begin() + first, candidates.end(), square)
                                              - candidates.begin());
        for (auto j = write; j < candidates.size(); ++j)
        {
            const auto i = candidates[j];
            candidates[write] = i;
            write += small[i / 2] != small[i / 2 - 1];
        }
        candidates.resize(write);
    }
    return large[0] + 1;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
