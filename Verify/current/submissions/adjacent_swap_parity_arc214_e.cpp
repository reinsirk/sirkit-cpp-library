#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: e457b1a7f748b97b7c000d29608a04c8bd395e0fd17994fb950da9cefbe41132
// Verify: https://atcoder.jp/contests/arc214/tasks/arc214_e
// Submission: https://atcoder.jp/contests/arc214/submissions/81344602

// Library: Algorithm/Adjacent_Swap_Parity.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/adjacent_swap_parity.md
// 参考（同値の要素の対応と交換回数の偶奇）: https://atcoder.jp/contests/arc214/editorial/15190
//
// API一覧
// adjacent_swap_distances_by_parity(from,to,compare={}): 隣接交換で一致させる最小回数を偶数・奇数別に返す。
// AdjacentSwapParityDistances{even,odd}: それぞれoptional<uint64_t>。その偶奇で到達できないときnullopt。
// 同値な2要素の交換も1回と数える。比較・列の要件はadjacent_swap_distanceと同じ、長さn<=INT_MAX。
// 計算量はO((n+1)log(n+2))時間・O(n+1)領域。
//
// [同梱の隣接交換距離]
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
//
// [同梱のFenwick木]
// [fenwick_tree<T>]
// fenwick_tree()/fenwick_tree(int n)/fenwick_tree(vector<T>): 空列/n要素の0/列から構築。O(n+1)時間・領域。
// add(int p,T x): 点加算。sum(int l,int r): 半開区間[l,r)の和をT値で返す。O(log(n+1))、空区間はT{}。
// 点添字は0<=p<size()、区間は0<=l<=r<=size()。
// ACL形式の公開APIをsirkit内に定義する。bool以外の整数は内部を符号なしにして型幅のmod 2^bitで計算する。
// その他のTはT{}が単位元の可換加法群とし、加減算・コピーをO(1)とする。要素数はintの範囲内。
// size()/empty(): 要素数/空か、O(1)。get(int p)/set(int p,T value): 点取得/代入、O(log(n+1))。
// lower_bound(target)/upper_bound(target): sum(0,i+1)>=target/>targetとなる最小int添字、なければsize()。O(log(n+1))。
// 境界探索は全要素が非負で、途中の和がTに収まり、加算と順序が整合すること。全要素の検査はしない。
// values(): 列を復元して返す。O(n+1)時間・追加O(n)。reset(int n)/reset(): n要素/現在の長さを0にする。O(旧n+n+1)。
// clear()/swap(other): 空にして容量保持/交換。O(旧n+1)/O(1)。コピーは独立、移動元は空として使える。
// 添字・区間は既定で検査しSKIP_RUNTIME_CHECKSで除く。容量・添字のオーバーフロー対策は残す。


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
#include <algorithm>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <bit>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstddef>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <limits>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <stdexcept>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <type_traits>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <utility>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

#ifndef SIRKIT_HLD_FENWICK_ACCESS_FORWARD_DEFINED
#define SIRKIT_HLD_FENWICK_ACCESS_FORWARD_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ { template<class Range> struct HldFenwickAccess; }
#endif

#ifndef SIRKIT_FENWICK_STORAGE_TYPE_DEFINED
#define SIRKIT_FENWICK_STORAGE_TYPE_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
template<class T, bool = std::is_integral_v<T> && !std::is_same_v<T, bool>>
struct FenwickStorage { using type = T; };
template<class T>
struct FenwickStorage<T, true> { using type = std::make_unsigned_t<T>; };
#if defined(__SIZEOF_INT128__)
template<> struct FenwickStorage<__int128> { using type = unsigned __int128; };
template<> struct FenwickStorage<unsigned __int128> { using type = unsigned __int128; };
#endif
}
#endif

#ifndef SIRKIT_FENWICK_TREE_DEFINED
#define SIRKIT_FENWICK_TREE_DEFINED
namespace detail {
inline std::size_t CheckedFenwickStorageSize(std::size_t n, std::size_t limit) {
    if (n > static_cast<std::size_t>(std::numeric_limits<int>::max()) || n >= limit)
        throw std::length_error("fenwick_tree: size");
    return n == 0 ? 0 : n + 1;
}
}

template<class T>
class fenwick_tree {
    // HLD所有時の読取り専用接続。通常のFenwick操作には使わない。
    using HldFenwickTag = void;
    template<class> friend struct /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::HldFenwickAccess;
    using Storage = typename /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::FenwickStorage<T>::type;
    std::vector<Storage> tree_;
    static constexpr bool can_pad = sizeof(Storage) == 8 && std::is_integral_v<T>;
    struct SizeFromStorage {};
    using StoredSize = std::conditional_t<can_pad, int, SizeFromStorage>;
    [[no_unique_address]] StoredSize size_{};
    static constexpr StoredSize stored_size(int n) noexcept {
        if constexpr (can_pad) return n;
        else return {};
    }
    // 大きな64ビット整数木では、512要素ごとに1要素空ける。
    static constexpr bool uses_padding(std::size_t n) noexcept {
        return can_pad && n >= (std::size_t{1} << 20);
    }
    template<bool Padded>
    static constexpr std::size_t offset(std::size_t index) noexcept {
        if constexpr (Padded) return index + (index >> 9);
        else return index;
    }
    static decltype(auto) to_storage(const T& value) {
        if constexpr (std::is_same_v<T, Storage>) return (value);
        else return static_cast<Storage>(value);
    }
    static decltype(auto) from_storage(Storage& value) {
        if constexpr (std::is_same_v<T, Storage>) return (value);
        else return static_cast<T>(value);
    }
    static std::size_t checked_size(int n) {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 0) throw std::invalid_argument("fenwick_tree: negative size");
#endif
        return static_cast<std::size_t>(n);
    }
    static std::size_t storage_size(std::size_t n) {
        const auto limit = std::vector<Storage>{}.max_size();
        const auto ordinary = detail::CheckedFenwickStorageSize(n, limit);
        if (!uses_padding(n)) return ordinary;
        const auto extent = offset<true>(n);
        if (extent >= limit)
            throw std::length_error("fenwick_tree: size");
        return extent + 1;
    }
    static std::size_t lowbit(std::size_t x) noexcept { return x & (~x + 1); }
    void check_index(int i) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (i < 0 || i >= size()) throw std::out_of_range("fenwick_tree: index");
#else
        (void)i;
#endif
    }
    void check_range(int l, int r) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (l < 0 || l > r || r > size()) throw std::out_of_range("fenwick_tree: range");
#else
        (void)l; (void)r;
#endif
    }
    template<bool Padded>
    Storage prefix(std::size_t r) const {
        Storage result{};
        for (; r; r -= lowbit(r)) result += tree_[offset<Padded>(r)];
        return result;
    }
    Storage prefix_unchecked(std::size_t r) const {
        if (uses_padding(static_cast<std::size_t>(size()))) return prefix<true>(r);
        return prefix<false>(r);
    }
    template<bool Padded>
    Storage get_node(std::size_t i) const {
        auto node = i + 1;
        Storage result = tree_[offset<Padded>(node)];
        const auto begin = node - lowbit(node);
        for (--node; node > begin; node -= lowbit(node)) result -= tree_[offset<Padded>(node)];
        return result;
    }
    Storage get_unchecked(std::size_t i) const {
        if (uses_padding(static_cast<std::size_t>(size()))) return get_node<true>(i);
        return get_node<false>(i);
    }
    template<bool Padded>
    void add_node(std::size_t i, std::size_t n, const Storage& delta) {
        for (++i;;) {
            tree_[offset<Padded>(i)] += delta;
            const auto step = lowbit(i);
            if (step > n - i) break;
            i += step;
        }
    }
    void add_unchecked(std::size_t i, const Storage& delta) {
        const auto n = static_cast<std::size_t>(size());
        if (uses_padding(n)) add_node<true>(i, n, delta);
        else add_node<false>(i, n, delta);
    }
    template<bool Padded>
    void build(const std::vector<T>& values) {
        const auto n = values.size();
        for (std::size_t i = 1; i <= n; ++i) {
            tree_[offset<Padded>(i)] += to_storage(values[i - 1]);
            const auto step = lowbit(i);
            if (step <= n - i) tree_[offset<Padded>(i + step)] += tree_[offset<Padded>(i)];
        }
    }
    template<bool Padded, class Skip>
    int find_boundary(std::size_t n, Skip skip) const {
        std::size_t index = 0;
        Storage current{};
        for (auto jump = std::bit_floor(n); jump; jump >>= 1) {
            if (jump <= n - index) {
                const auto next = index + jump;
                Storage candidate = current + tree_[offset<Padded>(next)];
                if (skip(candidate)) { current = std::move(candidate); index = next; }
            }
        }
        return static_cast<int>(index);
    }
    std::vector<T> copy_nodes(std::size_t n) const {
        if constexpr (can_pad) {
            if (uses_padding(n)) {
                std::vector<T> result;
                result.reserve(n);
                for (std::size_t i = 1; i <= n; ++i)
                    result.push_back(static_cast<T>(tree_[offset<true>(i)]));
                return result;
            }
        }
        return std::vector<T>(tree_.begin() + 1, tree_.end());
    }
public:
    fenwick_tree() = default;
    explicit fenwick_tree(int n) : tree_(storage_size(checked_size(n)), Storage{}), size_(stored_size(n)) {}
    template<class Values> requires std::is_same_v<Values, std::vector<T>>
    explicit fenwick_tree(const Values& values) : tree_(storage_size(values.size()), Storage{}), size_(stored_size(static_cast<int>(values.size()))) {
        if (uses_padding(values.size())) build<true>(values);
        else build<false>(values);
    }
    fenwick_tree(const fenwick_tree&) = default;
    fenwick_tree& operator=(const fenwick_tree&) = default;
    fenwick_tree(fenwick_tree&& other) noexcept : tree_(std::move(other.tree_)), size_(std::exchange(other.size_, StoredSize{})) { other.tree_.clear(); }
    fenwick_tree& operator=(fenwick_tree&& other) noexcept {
        if (this != &other) { tree_ = std::move(other.tree_); size_ = std::exchange(other.size_, StoredSize{}); other.tree_.clear(); }
        return *this;
    }
    int size() const noexcept {
        if constexpr (can_pad) return size_;
        else return tree_.empty() ? 0 : static_cast<int>(tree_.size() - 1);
    }
    bool empty() const noexcept { return size() == 0; }
    void add(int i, T delta) {
        check_index(i);
        add_unchecked(static_cast<std::size_t>(i), to_storage(delta));
    }
    T get(int i) const { check_index(i); return static_cast<T>(get_unchecked(static_cast<std::size_t>(i))); }
    void set(int i, T value) {
        check_index(i);
        const Storage delta = to_storage(value) - get_unchecked(static_cast<std::size_t>(i));
        add_unchecked(static_cast<std::size_t>(i), delta);
    }
    T sum(int l, int r) {
        check_range(l, r);
        return static_cast<T>(prefix_unchecked(static_cast<std::size_t>(r)) - prefix_unchecked(static_cast<std::size_t>(l)));
    }
    int lower_bound(const T& target) const {
        if (!(T{} < target)) return 0;
        const auto n = static_cast<std::size_t>(size());
        auto skip = [&](Storage& candidate) { return from_storage(candidate) < target; };
        if (uses_padding(n)) return find_boundary<true>(n, skip);
        return find_boundary<false>(n, skip);
    }
    int upper_bound(const T& target) const {
        if (target < T{}) return 0;
        const auto n = static_cast<std::size_t>(size());
        auto skip = [&](Storage& candidate) { return !(target < from_storage(candidate)); };
        if (uses_padding(n)) return find_boundary<true>(n, skip);
        return find_boundary<false>(n, skip);
    }
    std::vector<T> values() const {
        if (tree_.empty()) return {};
        const auto n = static_cast<std::size_t>(size());
        auto result = copy_nodes(n);
        for (auto i = n; i; --i) {
            const auto step = lowbit(i);
            if (step <= n - i) {
                if constexpr (std::is_same_v<T, Storage>) result[i + step - 1] -= result[i - 1];
                else {
                    const Storage difference = static_cast<Storage>(result[i + step - 1]) - static_cast<Storage>(result[i - 1]);
                    result[i + step - 1] = static_cast<T>(difference);
                }
            }
        }
        return result;
    }
    void reset(int n) {
        std::vector<Storage> replacement(storage_size(checked_size(n)), Storage{});
        tree_.swap(replacement);
        size_ = stored_size(n);
    }
    void reset() { std::fill(tree_.begin(), tree_.end(), Storage{}); }
    void clear() noexcept { tree_.clear(); size_ = StoredSize{}; }
    void swap(fenwick_tree& other) noexcept { tree_.swap(other.tree_); std::swap(size_, other.size_); }
};
#endif


} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <algorithm>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstddef>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstdint>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <functional>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <iterator>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <limits>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <numeric>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <optional>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <stdexcept>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

#ifndef SIRKIT_ADJACENT_SWAP_PARITY_DEFINED
#define SIRKIT_ADJACENT_SWAP_PARITY_DEFINED

struct AdjacentSwapParityDistances
{
    std::optional<std::uint64_t> even;
    std::optional<std::uint64_t> odd;
};

template <class From, class To, class Compare = std::less<>>
[[nodiscard]] AdjacentSwapParityDistances adjacent_swap_distances_by_parity(const From &from, const To &to, Compare compare = {})
{
    const auto n = static_cast<std::size_t>(std::size(from));
    if (n != static_cast<std::size_t>(std::size(to)))
    {
        return {};
    }
    if (n > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("adjacent_swap_distances_by_parity: input too long");
    }
    const auto matching = adjacent_swap_permutation(from, to, std::ref(compare));
    if (!matching)
    {
        return {};
    }
    const auto &permutation = *matching;
    std::vector<std::size_t> sorted(n);
    std::iota(sorted.begin(), sorted.end(), std::size_t{0});
    std::ranges::sort(sorted, [&](std::size_t a, std::size_t b)
                      {
                          if (std::invoke(compare, from[a], from[b]))
                          {
                              return true;
                          }
                          if (std::invoke(compare, from[b], from[a]))
                          {
                              return false;
                          }
                          return a < b;
                      });
    std::vector<std::size_t> before(n, n), after(n, n);
    for (std::size_t i = 1; i < n; ++i)
    {
        const auto l = sorted[i - 1], r = sorted[i];
        if (!std::invoke(compare, from[l], from[r]))
        {
            before[r] = l;
            after[l] = r;
        }
    }

    fenwick_tree<std::uint32_t> seen(static_cast<int>(n));
    const auto between_values = [&](std::size_t l, std::size_t r)
    {
        return seen.sum(static_cast<int>(permutation[l] + 1), static_cast<int>(permutation[r]));
    };
    std::vector<std::uint32_t> before_left(n);
    std::uint64_t minimum = 0;
    auto additional = std::numeric_limits<std::uint64_t>::max();
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto value = static_cast<int>(permutation[i]);
        minimum += i - seen.sum(0, value);
        if (before[i] != n)
        {
            const auto inside = between_values(before[i], i) - before_left[i]; // 端点を交差させると、内部の対応点ごとに2転倒増える。
            additional = std::min(additional, 2 * std::uint64_t{inside} + 1);
        }
        if (after[i] != n)
        {
            before_left[after[i]] = between_values(i, after[i]);
        }
        seen.add(value, 1);
    }

    std::optional<std::uint64_t> opposite;
    if (additional != std::numeric_limits<std::uint64_t>::max())
    {
        opposite = minimum + additional;
    }
    if ((minimum & 1u) == 0)
    {
        return {minimum, opposite};
    }
    return {opposite, minimum};
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify I/O: Verify/current/common/fast_io.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef SIRKIT_VERIFY_FAST_IO_DEFINED
#define SIRKIT_VERIFY_FAST_IO_DEFINED

// VerifyInput(file=stdin): 非所有のFILEから読む。別の入力方式と混用しない。
// >> 整数: 64bit以下の十進整数を読む。検査省略時は値域内の正しい入力を前提とする。
// >> char/string: 空白を飛ばし、1文字／空白までの文字列を読む。
// >> 浮動小数点: 十進文字列を変換する。通常のCロケールで使う。
// bool / !: 直前までの読み取りが成功しているか／失敗したかを返す。
class VerifyInput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<unsigned char, buffer_size + 1> buffer_;
    std::size_t position_ = 0, size_ = 0;
    bool good_ = true;

    int peek() {
        if (position_ == size_) {
            size_ = std::fread(buffer_.data(), 1, buffer_size, file_);
            buffer_[size_] = 0; // 補充後の末尾は常に数字でない番兵。
            position_ = 0;
            if (size_ == 0) return EOF;
        }
        return buffer_[position_];
    }

    int skip_space() {
        int c;
        while ((c = peek()) != EOF && c <= ' ') ++position_;
        if (c == EOF) good_ = false;
        return c;
    }

public:
    explicit VerifyInput(std::FILE* file = stdin) : file_(file) {}
    VerifyInput(const VerifyInput&) = delete;
    VerifyInput& operator=(const VerifyInput&) = delete;

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyInput& operator>>(T& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        bool negative = false;
        if (c == '-' || c == '+') {
            negative = c == '-';
            ++position_;
            c = peek();
        }
        if (c == EOF) {
            good_ = false;
            return *this;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (c < '0' || c > '9') {
            good_ = false;
            return *this;
        }
        // 先頭の0を除けば、20桁以下の末尾直前の値はuint64_tに収まる。
        while (c == '0') {
            ++position_;
            c = peek();
        }
        std::uint64_t previous = 0;
        unsigned last_digit = 0;
        std::size_t digits = 0;
#endif
        std::uint64_t value = 0;
#ifdef SKIP_RUNTIME_CHECKS
        // バッファ末尾の番兵で内側の範囲判定を省き、数字が境界をまたぐときだけ補充する。
        for (;;) {
            const unsigned char* first = buffer_.data() + position_;
            const unsigned char* cursor = first;
            while (static_cast<unsigned>(*cursor - '0') < 10) {
                value = value * 10 + static_cast<unsigned>(*cursor - '0');
                ++cursor;
            }
            position_ += static_cast<std::size_t>(cursor - first);
            if (position_ != size_) break;
            c = peek();
            if (c == EOF) break;
        }
#else
        while (c >= '0' && c <= '9') {
            previous = value;
            last_digit = static_cast<unsigned>(c - '0');
            if (digits <= 20) ++digits;
            value = value * 10 + static_cast<unsigned>(c - '0');
            ++position_;
            c = peek();
        }
#endif
#ifndef SKIP_RUNTIME_CHECKS
        constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
        if ((c != EOF && c > ' ') || digits > 20
            || (digits == 20 && (previous > maximum / 10
                || (previous == maximum / 10 && last_digit > maximum % 10)))) {
            good_ = false;
            return *this;
        }
        std::uint64_t limit = static_cast<std::uint64_t>(std::numeric_limits<T>::max());
        if constexpr (std::is_signed_v<T>) limit += negative;
        else if (negative && value != 0) good_ = false;
        if (value > limit) good_ = false;
        if (!good_) return *this;
#endif
        if constexpr (std::is_signed_v<T>) {
            constexpr std::uint64_t minimum_magnitude =
                static_cast<std::uint64_t>(std::numeric_limits<T>::max()) + 1;
            // -(最小値)は評価せず、絶対値が最大値+1のときだけ最小値を使う。
            result = negative
                ? (value == minimum_magnitude ? std::numeric_limits<T>::min()
                                  : static_cast<T>(-static_cast<T>(value)))
                : static_cast<T>(value);
        } else result = static_cast<T>(value);
        return *this;
    }

    VerifyInput& operator>>(char& result) {
        if (!good_) return *this;
        const int c = skip_space();
        if (c != EOF) {
            result = static_cast<char>(c);
            ++position_;
        }
        return *this;
    }

    VerifyInput& operator>>(std::string& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        result.clear();
        for (;;) {
            const std::size_t first = position_;
            while (position_ < size_ && buffer_[position_] > ' ') ++position_;
            result.append(reinterpret_cast<const char*>(buffer_.data() + first), position_ - first);
            if (position_ != size_ || peek() == EOF) break;
        }
        return *this;
    }

    template<class T> requires std::is_floating_point_v<T>
    VerifyInput& operator>>(T& result) {
        std::string token;
        *this >> token;
        if (!good_) return *this;
#ifndef SKIP_RUNTIME_CHECKS
        char* end = nullptr;
        const long double value = std::strtold(token.c_str(), &end);
        if (end != token.c_str() + token.size()) good_ = false;
        else result = static_cast<T>(value);
#else
        result = static_cast<T>(std::strtold(token.c_str(), nullptr));
#endif
        return *this;
    }
};

// VerifyOutput(file=stdout): 非所有のFILEへ書く。破棄時にflushし、FILEは閉じない。
// << 整数/char/文字列/浮動小数点: 値を出力する。整数は64bit以下に対応する。
// fixed(digits): 浮動小数点を小数点以下digits桁で出力する（digits>=0）。
// flush(): バッファの内容をFILEへ渡す。bool / !で書き込み失敗を確認できる。
class VerifyOutput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<char, buffer_size> buffer_;
    std::size_t size_ = 0;
    int precision_ = 6;
    bool fixed_ = false, good_ = true;

    void write(std::string_view text) {
        while (!text.empty() && good_) {
            if (size_ == buffer_.size()) flush();
            const auto count = std::min(text.size(), buffer_.size() - size_);
            std::memcpy(buffer_.data() + size_, text.data(), count);
            size_ += count;
            text.remove_prefix(count);
        }
    }

public:
    explicit VerifyOutput(std::FILE* file = stdout) : file_(file) {}
    VerifyOutput(const VerifyOutput&) = delete;
    VerifyOutput& operator=(const VerifyOutput&) = delete;
    ~VerifyOutput() { flush(); }

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    VerifyOutput& fixed(int digits) {
        if (digits < 0) throw std::invalid_argument("negative output precision");
        fixed_ = true;
        precision_ = digits;
        return *this;
    }

    void flush() noexcept {
        std::size_t written = 0;
        while (written < size_ && good_) {
            const auto count = std::fwrite(buffer_.data() + written, 1, size_ - written, file_);
            if (count == 0) good_ = false;
            written += count;
        }
        size_ = 0;
    }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyOutput& operator<<(T value) {
        if constexpr (std::is_same_v<T, bool>) return *this << static_cast<char>('0' + value);
        else {
            constexpr std::size_t capacity = std::numeric_limits<std::uint64_t>::digits10 + 3;
            if (buffer_.size() - size_ < capacity) flush();
            if (!good_) return *this;
            const auto end = std::to_chars(buffer_.data() + size_, buffer_.data() + size_ + capacity, value).ptr;
            size_ = static_cast<std::size_t>(end - buffer_.data());
            return *this;
        }
    }

    VerifyOutput& operator<<(char value) {
        if (size_ == buffer_.size()) flush();
        if (good_) buffer_[size_++] = value;
        return *this;
    }

    VerifyOutput& operator<<(std::string_view value) { write(value); return *this; }
    VerifyOutput& operator<<(const std::string& value) { write(value); return *this; }
    VerifyOutput& operator<<(const char* value) { write(value); return *this; }

    template<class T> requires std::is_floating_point_v<T>
    VerifyOutput& operator<<(T value) {
        char local[128];
        const char* format = fixed_ ? "%.*Lf" : "%.*Lg";
        const int count = std::snprintf(local, sizeof(local), format, precision_,
                                        static_cast<long double>(value));
        if (count < 0) good_ = false;
        else if (static_cast<std::size_t>(count) < sizeof(local))
            write(std::string_view(local, static_cast<std::size_t>(count)));
        else {
            std::vector<char> text(static_cast<std::size_t>(count) + 1);
            std::snprintf(text.data(), text.size(), format, precision_, static_cast<long double>(value));
            write(std::string_view(text.data(), static_cast<std::size_t>(count)));
        }
        return *this;
    }
};

inline VerifyInput verify_in;
inline VerifyOutput verify_out;
#endif


#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace
{
std::uint64_t Cost(std::optional<std::uint64_t> distance, std::uint64_t group, std::uint64_t parity)
{
    constexpr auto kImpossible = std::numeric_limits<std::uint64_t>::max();
    if (!distance || (parity == 1 && (group & 1u) == 0))
    {
        return kImpossible;
    }
    const auto cost = (*distance + group - 1) / group;
    return cost + ((group & 1u) != 0 && (cost & 1u) != parity);
}
} // namespace

int main()
{
    std::size_t tests{};
    verify_in >> tests;
    for (std::size_t test = 0; test < tests; ++test)
    {
        std::size_t n{};
        std::uint64_t group{};
        verify_in >> n >> group;
        std::vector<int> from(n), to(n);
        for (auto &value : from)
        {
            verify_in >> value;
        }
        for (auto &value : to)
        {
            verify_in >> value;
        }
        const auto lengths = sirkit::adjacent_swap_distances_by_parity(from, to);
        const auto best = std::min(Cost(lengths.even, group, 0), Cost(lengths.odd, group, 1));
        if (best == std::numeric_limits<std::uint64_t>::max())
        {
            verify_out << -1 << '\n';
        }
        else
        {
            verify_out << best << '\n';
        }
    }
}
