// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Adjacent_Swap_Distance.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/adjacent_swap_distance.md
//
// API一覧
// adjacent_swap_permutation(from,to,compare={}): from[i]に対応するtoの位置を添字iの順に返す。
// 同じ値の出現は先頭から順に対応させる。添字は0始まり。
// adjacent_swap_distance(from,to,compare={}): 隣接する2要素の交換でfromをtoへ変える最小回数。
// 変換できない場合はいずれもnullopt。compareで互いに小さくない値を同値と扱う。
// std::size・添字アクセスに対応する列で使用可。長さnはUINT32_MAX以下。O((n+1)log(n+2))時間・O(n+1)領域。
//
// [同梱の転倒数]
// inversion_count(values): i<jかつvalues[j]<values[i]の組数。O(n log(n+1))時間・O(n)領域。
// range_inversion_counts(values,ranges): 各半開区間[l,r)の転倒数を入力順で返す。
// Moのブロック幅をb、異なる値の数をsとする。接頭区間の差分をまとめる経路は
// O(1+n log(n+1)+q+n√s+n²/b+qb)時間。移動の少ない場合はFenwick木で集計する。O(n+q+1)領域。
// n≤UINT32_MAX。比較は狭義弱順序。要素が1個以下の区間の答えは0。重複値を扱う。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>
#include <functional>
#include <iterator>
#include <optional>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_INVERSIONS_DEFINED
#define SIRKIT_RANGE_INVERSIONS_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline void check_range_inversion_size(std::uint64_t size)
{
    if (size > std::numeric_limits<std::uint32_t>::max())
    {
        throw std::length_error("range_inversion_counts: too many elements");
    }
}

inline void check_range_inversion_interval([[maybe_unused]] std::size_t left, [[maybe_unused]] std::size_t right,
                                           [[maybe_unused]] std::size_t size)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (left > right || right > size)
    {
        throw std::out_of_range("range_inversion_counts: invalid interval");
    }
#endif
}

inline constexpr std::size_t range_inversion_table_limit = 16;

template <class T>
void small_range_inversion_counts(
    const std::vector<T> &values, std::span<const std::pair<std::size_t, std::size_t>> ranges,
    std::vector<std::uint64_t> &result)
{
    constexpr auto stride = range_inversion_table_limit + 1;
    std::array<unsigned short, stride * stride> table{};
    for (std::size_t right = 1; right <= values.size(); ++right)
    {
        unsigned short added = 0;
        for (auto left = right - 1; left > 0;)
        {
            --left;
            added += values[right - 1] < values[left];
            table[right * stride + left] = table[(right - 1) * stride + left] + added;
        }
    }
    for (std::size_t i = 0; i < ranges.size(); ++i)
    {
        const auto [left, right] = ranges[i];
        check_range_inversion_interval(left, right, values.size());
        result[i] = table[right * stride + left];
    }
}

struct RangeInversionQuery
{
    std::uint32_t left, right, block;
    std::size_t index;
};

inline void range_inversion_counting_offsets(std::span<std::size_t> counts)
{
    std::size_t total = 0;
    for (auto &count : counts)
    {
        const auto size = count;
        count = total;
        total += size;
    }
}

inline void order_range_inversion_queries(
    std::vector<RangeInversionQuery> &queries, std::size_t n, std::size_t block_size)
{
    if (queries.size() < n / 4)
    {
        std::ranges::sort(queries, [](const RangeInversionQuery &a, const RangeInversionQuery &b)
        {
            if (a.block != b.block)
            {
                return a.block < b.block;
            }
            return a.block % 2 == 0 ? a.right < b.right : b.right < a.right;
        });
        return;
    }

    // Sort by right endpoint first, then stably group by left block.
    std::vector<std::size_t> by_right(n + 1), by_block(n / block_size + 1);
    const auto position_key = [n](const RangeInversionQuery &query)
    {
        return query.block % 2 == 0 ? query.right : n - query.right;
    };
    for (const auto &query : queries)
    {
        ++by_right[position_key(query)];
        ++by_block[query.block];
    }
    range_inversion_counting_offsets(by_right);
    range_inversion_counting_offsets(by_block);

    std::vector<RangeInversionQuery> sorted(queries.size());
    for (const auto &query : queries)
    {
        sorted[by_right[position_key(query)]++] = query;
    }
    for (const auto &query : sorted)
    {
        queries[by_block[query.block]++] = query;
    }
}

template <class T>
std::size_t compress_range_inversion_values(const std::vector<T> &values, std::vector<std::uint32_t> &rank)
{
    if constexpr (std::is_integral_v<T> && sizeof(T) <= 4 && !std::is_same_v<T, bool>)
    {
        if (values.size() >= 4096)
        {
            using Unsigned = std::make_unsigned_t<T>;
            constexpr auto sign_bit = static_cast<Unsigned>(
                std::uint64_t{std::is_signed_v<T>} << std::numeric_limits<T>::digits);
            std::vector<std::uint64_t> items(values.size()), temporary(values.size());
            for (std::size_t i = 0; i < values.size(); ++i)
            {
                const auto key = static_cast<Unsigned>(static_cast<Unsigned>(values[i]) ^ sign_bit);
                items[i] = (std::uint64_t{key} << 32) | i;
            }
            constexpr unsigned digit_bits = 11;
            constexpr std::size_t bucket_count = 1 << digit_bits;
            for (unsigned shift = 32; shift < 64; shift += digit_bits)
            {
                const auto digit = [shift](std::uint64_t item) { return (item >> shift) & (bucket_count - 1); };
                std::array<std::size_t, bucket_count> counts{};
                for (auto item : items)
                {
                    ++counts[digit(item)];
                }
                range_inversion_counting_offsets(counts);
                for (auto item : items)
                {
                    temporary[counts[digit(item)]++] = item;
                }
                items.swap(temporary);
            }
            std::size_t distinct = 0;
            auto previous = std::numeric_limits<std::uint64_t>::max();
            for (auto item : items)
            {
                const auto value = item >> 32;
                distinct += value != previous;
                previous = value;
                rank[static_cast<std::uint32_t>(item)] = static_cast<std::uint32_t>(distinct - 1);
            }
            return distinct;
        }
    }

    std::vector<std::uint32_t> order(values.size());
    std::iota(order.begin(), order.end(), std::uint32_t{0});
    std::sort(order.begin(), order.end(), [&](auto a, auto b) { return values[a] < values[b]; });
    std::size_t distinct = 1;
    rank[order.front()] = 0;
    for (std::size_t i = 1; i < order.size(); ++i)
    {
        distinct += values[order[i - 1]] < values[order[i]];
        rank[order[i]] = static_cast<std::uint32_t>(distinct - 1);
    }
    return distinct;
}

inline bool sweep_range_inversions_is_worthwhile(
    std::span<const RangeInversionQuery> queries, std::size_t n, std::size_t value_block_size)
{
    if (n < 1024 || queries.size() < 256)
    {
        return false;
    }
    const auto distance = [](std::size_t a, std::size_t b) { return std::max(a, b) - std::min(a, b); };
    const auto insert_cost = std::uint64_t{n} * (1 + value_block_size / 8);
    std::uint64_t moves = 0;
    std::size_t left = 0, right = 0;
    for (const auto &query : queries)
    {
        moves += distance(right, query.right);
        moves += distance(left, query.left);
        if (moves >= insert_cost)
        {
            return true;
        }
        left = query.left;
        right = query.right;
    }
    return false;
}

template <class Counter = std::uint32_t>
inline void sweep_range_inversions(
    const std::vector<std::uint32_t> &rank, std::size_t distinct, std::size_t width,
    const std::vector<RangeInversionQuery> &queries, std::vector<std::uint64_t> &results)
{
    struct Event
    {
        std::uint32_t begin, end;
        // The query vector bounds the index well below SIZE_MAX/4.
        std::size_t query_and_flags;
    };

    // For cross(l,r) = #{i < l, j < r : a[i] > a[j]}, move right first,
    // then left. Group each move by the prefix length that stays fixed.
    const auto schedule_moves = [&](const auto &schedule)
    {
        std::size_t left = 0, right = 0;
        for (std::size_t i = 0; i < queries.size(); ++i)
        {
            const auto &query = queries[i];
            if (right != query.right)
            {
                schedule(left, right, static_cast<std::size_t>(query.right), i, true);
            }
            if (left != query.left)
            {
                schedule(query.right, left, static_cast<std::size_t>(query.left), i, false);
            }
            left = query.left;
            right = query.right;
        }
    };
    std::vector<std::size_t> start(rank.size() + 2);
    schedule_moves([&](auto prefix, auto, auto, auto, auto) { ++start[prefix + 1]; });
    std::partial_sum(start.begin(), start.end(), start.begin());
    std::vector<Event> events(start.back());
    {
        auto cursor = start;
        schedule_moves([&](auto prefix, auto from, auto to, auto query, auto greater)
        {
            const auto flags = (static_cast<std::size_t>(greater) << 1) | static_cast<std::size_t>(from > to);
            events[cursor[prefix]++] = {static_cast<std::uint32_t>(std::min(from, to)),
                                        static_cast<std::uint32_t>(std::max(from, to)), (query << 2) | flags};
        });
    }

    const auto shift = std::countr_zero(width);
    // Counting ranks below v reads one counter within its block and one
    // counter for all earlier blocks. Inserting a rank updates their suffixes.
    std::vector<Counter> local(distinct + 1);
    std::vector<std::uint32_t> blocks((distinct >> shift) + 1);
    std::vector<std::uint64_t> prefix_inversions(rank.size() + 1), unequal_pairs(rank.size() + 1);
    std::vector<std::uint64_t> delta(queries.size());
    const auto less = [&](std::size_t v)
    {
        return local[v] + blocks[v >> shift];
    };
    for (std::size_t prefix = 0; prefix <= rank.size(); ++prefix)
    {
        for (auto i = start[prefix]; i < start[prefix + 1]; ++i)
        {
            const auto &event = events[i];
            std::uint64_t count = 0;
            const auto inclusive = (event.query_and_flags >> 1) & 1;
            for (auto j = event.begin; j < event.end; ++j)
            {
                count += less(static_cast<std::size_t>(rank[j]) + inclusive);
            }
            if (inclusive != 0)
            {
                count = std::uint64_t{prefix} * (event.end - event.begin) - count;
            }
            // Store signed differences modulo 2^64. The reconstructed count fits.
            const auto mask = std::uint64_t{0} - (event.query_and_flags & 1);
            delta[event.query_and_flags >> 2] += (count ^ mask) - mask;
        }
        if (prefix != rank.size())
        {
            const auto value = static_cast<std::size_t>(rank[prefix]);
            const auto greater = prefix - less(value + 1);
            prefix_inversions[prefix + 1] = prefix_inversions[prefix] + greater;
            unequal_pairs[prefix + 1] = unequal_pairs[prefix] + greater + less(value);
            const auto block = value >> shift;
            const auto end = std::min(local.size(), (block + 1) * width);
            for (auto i = value + 1; i < end; ++i)
            {
                ++local[i];
            }
            for (auto i = block + 1; i < blocks.size(); ++i)
            {
                ++blocks[i];
            }
        }
    }

    std::uint64_t cross = 0;
    for (std::size_t i = 0; i < queries.size(); ++i)
    {
        const auto &query = queries[i];
        cross += delta[i];
        results[query.index] = prefix_inversions[query.right] - prefix_inversions[query.left] +
                               unequal_pairs[query.left] - cross;
    }
}
} // namespace detail

template <class T>
std::vector<std::uint64_t> range_inversion_counts(
    const std::vector<T> &values, std::span<const std::pair<std::size_t, std::size_t>> ranges)
{
    const auto n = values.size();
    detail::check_range_inversion_size(n);
    std::vector<std::uint64_t> result(ranges.size());
    if (ranges.empty())
    {
        return result;
    }
    if (n <= detail::range_inversion_table_limit)
    {
        detail::small_range_inversion_counts(values, ranges, result);
        return result;
    }

    std::vector<detail::RangeInversionQuery> queries;
    queries.reserve(ranges.size());
    for (std::size_t i = 0; i < ranges.size(); ++i)
    {
        const auto [left, right] = ranges[i];
        detail::check_range_inversion_interval(left, right, n);
        if (right - left > 1)
        {
            queries.push_back({static_cast<std::uint32_t>(left), static_cast<std::uint32_t>(right), 0, i});
        }
    }
    if (queries.empty())
    {
        return result;
    }
    const auto block_size = std::max<std::size_t>(
        1, static_cast<std::size_t>(1.2L * n / std::sqrt(static_cast<long double>(queries.size()))));
    for (auto &query : queries)
    {
        query.block = static_cast<std::uint32_t>(query.left / block_size);
    }
    detail::order_range_inversion_queries(queries, n, block_size);

    std::vector<std::uint32_t> rank(n);
    const auto distinct = detail::compress_range_inversion_values(values, rank);
    if (distinct == 1)
    {
        return result;
    }
    const auto value_block_size = std::bit_floor(static_cast<std::size_t>(std::sqrt(static_cast<double>(distinct))));
    if (detail::sweep_range_inversions_is_worthwhile(queries, n, value_block_size))
    {
        // A local counter never exceeds the total occurrences in its
        // value block. Use byte counters when they can represent that total.
        constexpr std::size_t byte_width = 128;
        const auto width = std::max(value_block_size / 4, std::min(value_block_size, byte_width));
        const auto shift = std::countr_zero(width);
        std::vector<std::uint16_t> frequencies((distinct >> shift) + 1);
        bool fits = true;
        for (auto value : rank)
        {
            if (++frequencies[value >> shift] > std::numeric_limits<std::uint8_t>::max())
            {
                fits = false;
                break;
            }
        }
        if (fits)
        {
            detail::sweep_range_inversions<std::uint8_t>(rank, distinct, width, queries, result);
            return result;
        }
        detail::sweep_range_inversions(rank, distinct, value_block_size, queries, result);
        return result;
    }

    std::vector<std::uint32_t> tree(distinct);
    const auto add = [&](std::size_t index, std::uint32_t delta)
    {
        for (; index < tree.size(); index |= index + 1)
        {
            tree[index] += delta;
        }
    };
    const auto count = [&](std::size_t end)
    {
        std::uint32_t total = 0;
        for (; end != 0; end &= end - 1)
        {
            total += tree[end - 1];
        }
        return total;
    };
    std::uint64_t inversions = 0;
    std::size_t left = 0, right = 0;
    for (const auto &query : queries)
    {
        const auto wanted_left = query.left, wanted_right = query.right;
        while (left > wanted_left)
        {
            const auto r = rank[--left];
            inversions += count(r);
            add(r, 1);
        }
        while (right < wanted_right)
        {
            const auto r = rank[right];
            inversions += right - left - count(static_cast<std::size_t>(r) + 1);
            add(r, 1);
            ++right;
        }
        while (left < wanted_left)
        {
            const auto r = rank[left++];
            inversions -= count(r);
            add(r, std::numeric_limits<std::uint32_t>::max());
        }
        while (right > wanted_right)
        {
            const auto r = rank[--right];
            inversions -= right - left + 1 - count(static_cast<std::size_t>(r) + 1);
            add(r, std::numeric_limits<std::uint32_t>::max());
        }
        result[query.index] = inversions;
    }
    return result;
}

template <class T>
std::uint64_t inversion_count(const std::vector<T> &values)
{
    const std::pair<std::size_t, std::size_t> range{0, values.size()};
    return range_inversion_counts(values, {&range, 1}).front();
}

#endif

#ifndef SIRKIT_ADJACENT_SWAP_DISTANCE_DEFINED
#define SIRKIT_ADJACENT_SWAP_DISTANCE_DEFINED

template<class From, class To, class Compare = std::less<>>
std::optional<std::vector<std::size_t>> adjacent_swap_permutation(const From &from, const To &to, Compare compare = {})
{
    const auto n = static_cast<std::size_t>(std::size(from));
    if (n != static_cast<std::size_t>(std::size(to)))
    {
        return std::nullopt;
    }
    detail::check_range_inversion_size(n);
    const auto sorted_indices = [&](const auto &values) {
        std::vector<std::size_t> order(n);
        std::iota(order.begin(), order.end(), std::size_t{0});
        std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
            if (std::invoke(compare, values[a], values[b]))
            {
                return true;
            }
            if (std::invoke(compare, values[b], values[a]))
            {
                return false;
            }
            return a < b;
        });
        return order;
    };
    const auto sources = sorted_indices(from);
    const auto targets = sorted_indices(to);
    std::vector<std::size_t> permutation(n);
    for (std::size_t rank = 0; rank < n; ++rank)
    {
        const auto first = sources[rank];
        const auto second = targets[rank];
        if (std::invoke(compare, from[first], to[second]) || std::invoke(compare, to[second], from[first]))
        {
            return std::nullopt;
        }
        permutation[first] = second;
    }
    return permutation;
}

template<class From, class To, class Compare = std::less<>>
std::optional<std::uint64_t> adjacent_swap_distance(const From &from, const To &to, Compare compare = {})
{
    const auto permutation = adjacent_swap_permutation(from, to, std::move(compare));
    if (!permutation)
    {
        return std::nullopt;
    }
    // 同値な要素どうしの順序を保った対応なら、余分な交差がない。
    return inversion_count(*permutation);
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
