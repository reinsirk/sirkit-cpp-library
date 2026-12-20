// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: String/Number_Of_Subsequences.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/number_of_subsequences.md
//
// API一覧
// count_distinct_subsequences(sequence, modulus=998244353): 空でない相異なる部分列の個数を法modulusで返す。
// 入力は整数を値型とする、長さ既知のランダムアクセス範囲。符号付きの負数や整数型の最大値も可。
// 空列なら0。法はuint64_tで1以上、0の場合はinvalid_argument。
// 要素数N、整数型のビット幅Bに対しO(NB)時間、O(N)追加領域。値域が狭ければO(N)時間。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <numeric>
#include <ranges>
#include <stdexcept>
#include <type_traits>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_COUNT_DISTINCT_SUBSEQUENCES_DEFINED
#define SIRKIT_COUNT_DISTINCT_SUBSEQUENCES_DEFINED

namespace detail
{
template <std::integral Symbol>
constexpr auto SubsequenceUnsigned(Symbol symbol)
{
    if constexpr (std::same_as<Symbol, bool>)
    {
        return static_cast<unsigned char>(symbol);
    }
    else
    {
        return static_cast<std::make_unsigned_t<Symbol>>(symbol);
    }
}

template <class Sequence, class Index>
std::uint64_t CountSubsequenceCodes(const Sequence &sequence, Index index, std::size_t symbols, std::uint64_t modulus)
{
    std::vector<std::uint64_t> before_previous(symbols);
    std::uint64_t total = 1;
    for (const auto value : sequence)
    {
        auto &previous = before_previous[index(value)];
        // 現在の記号を追加する/しないで倍にし、前回の同じ記号で既に作った部分列を引く。
        const auto gap = modulus - total;
        const auto doubled = total >= gap ? total - gap : total + total;
        const auto next = doubled >= previous ? doubled - previous : modulus - (previous - doubled);
        previous = total;
        total = next;
    }
    return total == 0 ? modulus - 1 : total - 1;
}
} // namespace detail

template <class Sequence>
    requires std::ranges::random_access_range<const Sequence> && std::ranges::sized_range<const Sequence> &&
             std::integral<std::ranges::range_value_t<const Sequence>>
std::uint64_t count_distinct_subsequences(const Sequence &sequence, std::uint64_t modulus = 998'244'353)
{
    if (modulus == 0)
    {
        throw std::invalid_argument("count_distinct_subsequences: modulus must be positive");
    }
    const auto size = static_cast<std::size_t>(std::ranges::size(sequence));
    if (size == 0 || modulus == 1)
    {
        return 0;
    }

    using Symbol = std::ranges::range_value_t<const Sequence>;
    using Difference = std::ranges::range_difference_t<const Sequence>;
    using Unsigned = decltype(detail::SubsequenceUnsigned(Symbol{}));
    const auto [min_value, max_value] = std::ranges::minmax_element(sequence);
    const auto minimum = detail::SubsequenceUnsigned(static_cast<Symbol>(*min_value));
    const auto offset = [minimum](Symbol value)
    {
        return static_cast<Unsigned>(detail::SubsequenceUnsigned(value) - minimum);
    };
    const auto width = offset(static_cast<Symbol>(*max_value));
    if (width < size)
    {
        return detail::CountSubsequenceCodes(sequence, offset, static_cast<std::size_t>(width) + 1, modulus);
    }

    const auto first = std::ranges::begin(sequence);
    const auto value_at = [&](std::size_t i)
    {
        return offset(static_cast<Symbol>(first[static_cast<Difference>(i)]));
    };
    constexpr std::size_t radix = 256;
    Unsigned varying = 0;
    bool ascending = true, descending = true;
    if (size >= radix)
    {
        // 最小値からの差には必ず0があるなので、全要素のORに立つビットだけが変化する。
        auto prev = value_at(0);
        varying = prev;
        for (std::size_t i = 1; i < size; ++i)
        {
            const auto value = value_at(i);
            varying |= value;
            ascending &= prev <= value;
            descending &= prev >= value;
            prev = value;
        }
        // 種類の少ない列では、整列せずに出現順で番号を付ける。
        std::array<Unsigned, 8> seen{};
        std::size_t distinct = 0;
        std::vector<std::uint8_t> ids;
        ids.reserve(size);
        for (std::size_t i = 0; i < size; ++i)
        {
            const auto value = value_at(i);
            std::size_t j = 0;
            while (j < distinct && seen[j] != value) ++j;
            if (j == distinct)
            {
                if (distinct == seen.size()) break;
                seen[distinct++] = value;
            }
            ids.push_back(static_cast<std::uint8_t>(j));
        }
        if (ids.size() == size)
        {
            return detail::CountSubsequenceCodes(ids, std::identity{}, distinct, modulus);
        }
    }

    std::vector<std::size_t> code(size);
    std::size_t last_code = 0;
    {
        std::vector<std::size_t> order(size);
        std::iota(order.begin(), order.end(), std::size_t{0});
        if (size < radix)
        {
            std::ranges::sort(order, {}, [&](std::size_t i)
            {
                return static_cast<Symbol>(first[static_cast<Difference>(i)]);
            });
        }
        else if (!ascending && !descending)
        {
            // 下位桁から安定に分配する。単調列は既に同じ値が連続する。
            const auto bits = std::bit_width(varying);
            for (int shift = 0; shift < bits; shift += 8)
            {
                if (((varying >> shift) & 255u) == 0) continue;
                std::array<std::size_t, radix> counts{};
                const auto digit = [&](auto i) { return (value_at(i) >> shift) & 255u; };
                for (std::size_t i = 0; i < size; ++i) ++counts[digit(i)];
                std::size_t start = 0;
                for (auto &count : counts)
                {
                    const auto length = count;
                    count = start;
                    start += length;
                }
                for (auto i : order) code[counts[digit(i)]++] = i;
                order.swap(code);
            }
        }
        auto previous = value_at(order.front());
        for (const auto i : order)
        {
            const auto value = value_at(i);
            last_code += value != previous;
            code[i] = last_code;
            previous = value;
        }
    }
    return detail::CountSubsequenceCodes(code, std::identity{}, last_code + 1, modulus);
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
