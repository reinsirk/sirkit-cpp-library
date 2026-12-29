// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: String/Lexicographic_Concatenation.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/lexicographic_concatenation.md
// 参考（並べ替えの原理）: https://info.atcoder.jp/entry/algorithm_lectures/lex_min_string_concatenation
//
// API一覧
// lexicographic_concatenation_order(words): 連結結果が辞書順最小になる0始まりの添字の並びを返す。
// second_lexicographic_concatenation(words): 全順列の連結結果を重複も含めて数え、辞書順で2番目を返す。
// 2語未満なら長さを検査せずnulloptを返す。wordsはstring_viewの列。空文字列も扱い、符号なしバイト順で比べる。
// n語、総長LでO(n+L+1)時間、戻り値を除きO(n+1)領域。通常版では読み取る総長がINT_MAX-2を超えるとlength_error。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_LEXICOGRAPHIC_CONCATENATION_DEFINED
#define SIRKIT_LEXICOGRAPHIC_CONCATENATION_DEFINED

namespace detail
{
inline std::size_t ExtendConcatenationLength(std::size_t length, std::size_t word)
{
#ifndef SKIP_RUNTIME_CHECKS
    constexpr auto kLimit = static_cast<std::size_t>(std::numeric_limits<int>::max()) - 2;
    if (word > kLimit - length)
    {
        throw std::length_error("lexicographic_concatenation_order: input too long");
    }
#endif
    return length + word;
}

struct ConcatenationOrder
{
    std::vector<std::size_t> indices;
    std::size_t length = 0;
    bool tied = false;
};

// 総長が同じ2列を、空でない語どうしの境界まで順に比べる。
template <std::size_t N>
inline std::strong_ordering CompareConcatenations(std::array<std::string_view, N> left, std::array<std::string_view, N> right)
{
    for (std::size_t i = 0, j = 0; i < N;)
    {
        const auto length = std::min(left[i].size(), right[j].size());
        const auto different = left[i].substr(0, length) <=> right[j].substr(0, length);
        if (different != 0)
        {
            return different;
        }
        left[i].remove_prefix(length);
        right[j].remove_prefix(length);
        i += left[i].empty();
        j += right[j].empty();
    }
    return std::strong_ordering::equal;
}

// 空文字列は先頭に集める。短い方を a とし、先頭の a が一致すれば
// 残る b と「b の残り + a」を、b の切れ目で2回に分けて比べる。
inline std::strong_ordering ComparePeriodicWords(std::string_view a, std::string_view b)
{
    if (a.empty() || b.empty())
    {
        return b.empty() <=> a.empty();
    }
    const bool swapped = a.size() > b.size();
    if (swapped)
    {
        std::swap(a, b);
    }
    auto comparison = a <=> b.substr(0, a.size());
    if (comparison == 0 && a.size() != b.size())
    {
        const auto rest = b.size() - a.size();
        comparison = b.substr(0, rest) <=> b.substr(a.size());
        if (comparison == 0)
        {
            comparison = b.substr(rest) <=> a;
        }
    }
    return swapped ? 0 <=> comparison : comparison;
}

// 元の語の範囲で連続して読める共通部分を、1回に最大64バイト飛ばす。
inline std::size_t SkipCommonWordPrefix(std::span<const std::string_view> words,
                                        std::span<const std::size_t> ids, std::size_t depth)
{
    constexpr std::size_t kLookahead = 64;
    const auto first = words[ids.front()];
    if (depth >= first.size())
    {
        return depth;
    }
    const auto x = first.substr(depth, kLookahead);
    auto length = x.size();
    for (const auto id : ids.subspan(1))
    {
        const auto y = words[id];
        if (depth >= y.size())
        {
            return depth;
        }
        length = std::min(length, y.size() - depth);
        if (x.substr(0, length) != y.substr(depth, length))
        {
            const auto first_difference = std::mismatch(x.begin(), x.begin() + length, y.begin() + depth);
            length = static_cast<std::size_t>(first_difference.first - x.begin());
            if (length == 0)
            {
                break;
            }
        }
    }
    return depth + length;
}

inline unsigned char PeriodicByte(std::string_view word, std::size_t depth)
{
    if (depth >= word.size())
    {
        depth -= word.size();
        if (depth >= word.size())
        {
            depth %= word.size();
        }
    }
    return static_cast<unsigned char>(word[depth]);
}

// 周期列を先頭から1バイトずつ基数ソートする。同じ組で元の長さの2倍以上を
// 読んだ語どうしは以降も一致する。循環リストにつなぎ、代表だけを次の処理に残す。
inline void SortPeriodicWords(std::span<const std::string_view> words, std::span<std::size_t> order, bool uniform)
{
    struct Bucket
    {
        std::size_t first, end, depth;
    };
    constexpr std::size_t kSmall = 16;
    const auto less = [&](std::size_t a, std::size_t b)
    {
        return ComparePeriodicWords(words[a], words[b]) < 0;
    };
    if (order.size() > kSmall)
    {
        const auto begin = std::partition(order.begin(), order.end(), [&](std::size_t i)
                                          {
                                              return words[i].empty();
                                          });
        order = order.subspan(static_cast<std::size_t>(begin - order.begin()));
    }
    if (order.size() <= kSmall)
    {
        std::sort(order.begin(), order.end(), less);
        return;
    }
    const auto none = words.size();
    std::vector<Bucket> work{{0, order.size(), 0}};
    std::vector<std::size_t> scratch(order.size()), next;
    std::vector<unsigned char> digits(order.size());
    std::array<std::size_t, 256> count{}, pos{};
    while (!work.empty())
    {
        const auto [first, end, depth] = work.back();
        work.pop_back();
        if (uniform && depth == words.front().size())
        {
            continue;
        }
        if (end - first <= kSmall)
        {
            std::sort(order.begin() + first, order.begin() + end, less);
            continue;
        }
        count.fill(0);
        auto representative = none, active = first;
        for (auto i = first; i < end; ++i)
        {
            const auto id = order[i];
            const auto word = words[id];
            if (word.size() <= depth / 2)
            {
                if (representative != none)
                {
                    if (next.empty())
                    {
                        next.resize(words.size());
                        std::iota(next.begin(), next.end(), std::size_t{0});
                    }
                    std::swap(next[representative], next[id]);
                    continue;
                }
                representative = id;
            }
            order[active] = id;
            const auto digit = PeriodicByte(word, depth);
            digits[active++] = digit;
            ++count[digit];
        }
        std::fill(order.begin() + active, order.begin() + end, none);
        if (count[digits[first]] == active - first)
        {
            const auto shared = SkipCommonWordPrefix(words, order.subspan(first, active - first), depth + 1);
            work.push_back({first, active, shared});
            continue;
        }

        auto position = first;
        for (std::size_t label = 0; label < count.size(); ++label)
        {
            pos[label] = position;
            position += count[label];
            if (count[label] > 1)
            {
                work.push_back({pos[label], position, depth + 1});
            }
        }
        for (auto i = first; i < active; ++i)
        {
            scratch[pos[digits[i]]++] = order[i];
        }
        std::copy(scratch.begin() + first, scratch.begin() + active, order.begin() + first);
    }

    if (!next.empty())
    {
        scratch.clear();
        for (const auto id : order)
        {
            if (id == none)
            {
                continue;
            }
            auto i = id;
            do
            {
                scratch.push_back(i);
                i = next[i];
            } while (i != id);
        }
        std::copy(scratch.begin(), scratch.end(), order.begin());
    }
}

inline ConcatenationOrder BuildConcatenationOrder(std::span<const std::string_view> words, bool check_ties)
{
    ConcatenationOrder result;
    result.indices.resize(words.size());
    std::iota(result.indices.begin(), result.indices.end(), std::size_t{0});
    bool uniform = true;
    for (const auto word : words)
    {
        result.length = ExtendConcatenationLength(result.length, word.size());
        result.tied |= word.empty();
        uniform &= word.size() == words.front().size();
    }
    bool rises = false, falls = false;
    for (std::size_t i = 1; i < words.size(); ++i)
    {
        const auto cmp = ComparePeriodicWords(words[i - 1], words[i]);
        result.tied |= cmp == 0;
        rises |= cmp < 0;
        falls |= cmp > 0;
        if (rises && falls)
        {
            break;
        }
    }
    if (!rises || !falls)
    {
        if (falls)
        {
            std::reverse(result.indices.begin(), result.indices.end());
        }
        return result;
    }
    SortPeriodicWords(words, result.indices, uniform);
    if (check_ties && !result.tied)
    {
        result.tied = std::adjacent_find(result.indices.begin(), result.indices.end(),
                                         [&](std::size_t a, std::size_t b)
                                         {
                                             return ComparePeriodicWords(words[a], words[b]) == 0;
                                         }) != result.indices.end();
    }
    return result;
}

inline std::optional<std::string> ConcatenateInOrder(std::span<const std::string_view> words, std::span<const std::size_t> order, std::size_t length)
{
    std::optional<std::string> result{std::in_place};
    result->resize_and_overwrite(length, [&](char *dest, std::size_t) noexcept
                                 {
                                     for (const auto i : order)
                                     {
                                         const auto word = words[i];
                                         dest = std::copy(word.begin(), word.end(), dest);
                                     }
                                     return length;
                                 });
    return result;
}
}

[[nodiscard]] inline std::vector<std::size_t> lexicographic_concatenation_order(
    std::span<const std::string_view> words)
{
    return detail::BuildConcatenationOrder(words, false).indices;
}

[[nodiscard]] inline std::optional<std::string> second_lexicographic_concatenation(
    std::span<const std::string_view> words)
{
    if (words.size() < 2)
    {
        return std::nullopt;
    }
    if (words.size() == 2)
    {
        const auto size = detail::ExtendConcatenationLength(detail::ExtendConcatenationLength(0, words[0].size()), words[1].size());
        const std::size_t first = detail::ComparePeriodicWords(words[0], words[1]) < 0;
        return detail::ConcatenateInOrder(words, std::array{first, 1 - first}, size);
    }
    auto [indices, length, tied] = detail::BuildConcatenationOrder(words, true);
    const auto n = indices.size();
    if (!tied)
    {
        // 最後の組と重ならない隣接交換は、最後の組の交換より早く最小値と異なる。
        // 重複がなければ、末尾3語の2通りの隣接交換だけを比べる。
        const auto a = words[indices[n - 3]], b = words[indices[n - 2]], c = words[indices[n - 1]];
        const bool last = detail::CompareConcatenations(std::array{a, c, b}, std::array{b, a, c}) < 0;
        std::swap(indices[n - 2], indices[last ? n - 1 : n - 3]);
    }
    return detail::ConcatenateInOrder(words, indices, length);
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
