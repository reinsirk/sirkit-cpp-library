// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Offline_Range_Count_Sum.cpp
// 参考（多分木の累積和）: https://en.algorithmica.org/hpc/data-structures/segment-trees/
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/offline_range_count_sum.md
//
// API一覧
// RangeUpperBoundQuery<T>{left,right,upper}: 0始まり半開区間[left,right)と上限。Tはint32_tかuint32_t。
// offline_range_count_sum_leq(values,queries): 各区間で値がupper以下の要素の個数と和を入力順に返す。
//   valuesは同じTの連続列、queriesは長さとランダムアクセスを持つ照会列。どちらも変更しない。
// RangeCountSum{count,sum}: 個数はuint32_t、合計はint64_t。重複も数え、空区間では両方0。
// n,qは各INT32_MAX以下。時間O((n+q+1)log(n+2))、追加領域O(n+q+1)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <ranges>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_OFFLINE_RANGE_COUNT_SUM_DEFINED
#define SIRKIT_OFFLINE_RANGE_COUNT_SUM_DEFINED

template <class T = std::int32_t>
    requires(std::same_as<T, std::int32_t> || std::same_as<T, std::uint32_t>)
struct RangeUpperBoundQuery
{
    using value_type = T;
    std::size_t left, right;
    T upper;
};

struct RangeCountSum
{
    std::uint32_t count;
    std::int64_t sum;

    bool operator==(const RangeCountSum &) const = default;
};

namespace detail
{
class OfflineRangeCountSum
{
    using Index = std::uint32_t;
    using Word = std::uint64_t;
    static constexpr Index kQuery = Index{1} << 31;
    struct Event
    {
        Index key, id;
    };

    // 位置の下位16ビットを4桁に分け、各桁の子の境界に排他的前方和を持つ。
    // 部分ブロックには最大65535個しかないため、和48ビットと個数16ビットを足し合わせられる。
    class Prefixes
    {
        struct alignas(64) Block
        {
            Word sums[16];
        };
        static constexpr auto kMasks = []
        {
            std::array<Block, 16> masks{};
            for (Index i = 0; i < 16; ++i)
            {
                for (Index j = i + 1; j < 16; ++j)
                {
                    masks[i].sums[j] = ~Word{};
                }
            }
            return masks;
        }();

        std::array<std::vector<Block>, 4> levels_;
        // 完全な65536要素ブロックは個数と和を別々に持つ。
        alignas(64) std::array<Word, 8> sums_{};
        alignas(64) std::array<Index, 8> counts_{};
        std::vector<RangeCountSum> fenwick_;

        static Word partial(const std::vector<Block> &level, Index end)
        {
            return level[end >> 4].sums[end & 15];
        }
        static void add_partial(std::vector<Block> &level, Index pos, Word value)
        {
            auto &block = level[pos >> 4];
            const auto &mask = kMasks[pos & 15];
            for (Index j = 0; j < 16; ++j)
            {
                block.sums[j] += mask.sums[j] & value;
            }
        }

        RangeCountSum prefix(Index end) const
        {
            const Word part = partial(levels_[0], end) + partial(levels_[1], end >> 4) +
                              partial(levels_[2], end >> 8) + partial(levels_[3], end >> 12);
            end >>= 16;
            RangeCountSum result{static_cast<Index>(part & 65535), static_cast<std::int64_t>(part >> 16)};
            if (fenwick_.empty())
            {
                result.count += counts_[end];
                result.sum += static_cast<std::int64_t>(sums_[end]);
                return result;
            }
            for (; end; end &= end - 1)
            {
                result.count += fenwick_[end].count;
                result.sum += fenwick_[end].sum;
            }
            return result;
        }

    public:
        explicit Prefixes(Index n)
        {
            for (auto &level : levels_)
            {
                n >>= 4;
                level.resize(n + 1);
            }
            if (n >= counts_.size())
            {
                fenwick_.resize(n + 1);
            }
        }

        auto leaf_bytes() const
        {
            return std::as_bytes(std::span(levels_[0]));
        }

        void add(Index pos, Index key)
        {
            const auto packed = (Word{key} << 16) + 1;
            add_partial(levels_[0], pos, packed);
            add_partial(levels_[1], pos >> 4, packed);
            add_partial(levels_[2], pos >> 8, packed);
            add_partial(levels_[3], pos >> 12, packed);
            pos >>= 16;
            if (fenwick_.empty())
            {
                const auto &mask = kMasks[pos];
                for (Index j = 0; j < 8; ++j)
                {
                    sums_[j] += mask.sums[j] & key;
                    counts_[j] += mask.sums[j] & 1;
                }
                return;
            }
            for (++pos; pos < fenwick_.size(); pos += pos & -pos)
            {
                ++fenwick_[pos].count;
                fenwick_[pos].sum += key;
            }
        }

        RangeCountSum range(Index left, Index right) const
        {
            const auto l = prefix(left), r = prefix(right);
            return {r.count - l.count, r.sum - l.sum};
        }
    };

    template <class T>
    static constexpr Index key(T value) noexcept
    {
        return static_cast<Index>(value) - static_cast<Index>(std::numeric_limits<T>::min());
    }

    static Index offsets(std::span<Index> counts)
    {
        Index start = 0, largest = 0;
        for (auto &count : counts)
        {
            largest = std::max(largest, count);
            start += std::exchange(count, start);
        }
        return largest;
    }

    // 上位11ビットによる区分に、値の集中する範囲の細かい区分を加える。
    // どちらも単調なので順序は変わらず、標本が外れても区分内は下位21ビットで整列できる。
    struct Buckets
    {
        static constexpr Index kBins = 2048 + 513;
        Index shift, base;
        bool refine;

        template <class T, class Iterator>
        Buckets(std::span<const T> a, Iterator queries, Index q, Index minimum, Index maximum)
        {
            std::array<Index, 192> sample;
            for (Index i = 0; i < 96; ++i)
            {
                sample[2 * i] = key(a[a.size() * Word{i} / 96]);
                sample[2 * i + 1] = key(queries[Word{q} * i / 96].upper);
            }
            std::sort(sample.begin(), sample.end());
            const int bits = std::bit_width(sample[8] ^ sample[183]);
            shift = std::clamp(bits - 9, 0, 21);
            base = (sample[8] >> shift) & ~Index{511};
            if (shift == 21)
            {
                base = 0;
            }
            refine = false;
            if (shift < 21)
            {
                Index diff = minimum ^ maximum;
                for (auto v : a)
                {
                    diff |= key(v) ^ minimum;
                }
                refine = (diff >> (shift + 9)) != 0;
            }
        }

        Index operator()(Index x) const
        {
            const auto coarse = x >> 21;
            const auto fine = x >> shift;
            if (!refine)
            {
                return fine - base;
            }
            return coarse + (fine < base ? 0 : 1 + std::min<Index>(fine - base, 512));
        }
    };

    // 同じ値なら元の配列の要素が照会より先になるよう、全段で安定に分配する。
    static const Event *sort_bucket(Event *events, Index len, Event *tmp)
    {
        Index diff = 0;
        for (Index i = 1; i < len; ++i)
        {
            diff |= events[i].key ^ events[0].key;
        }
        if (!diff)
        {
            return events;
        }
        // 小さい区分では同値の順序を保って挿入する。基数ソートが1段で済む
        // 場合は度数表を作る負担が小さくなるので、切り替える件数も下げる。
        const Index limit = diff < 1024 ? 24 : 32;
        if (len <= limit)
        {
            for (Index i = 1; i < len; ++i)
            {
                const auto current = events[i];
                auto j = i;
                while (j && current.key < events[j - 1].key)
                {
                    events[j] = events[j - 1];
                    --j;
                }
                events[j] = current;
            }
            return events;
        }
        std::array<Index, 1024> low{};
        std::array<Index, 2048> high{};
        if (diff < 1024)
        {
            for (Index i = 0; i < len; ++i)
            {
                ++low[events[i].key & 1023];
            }
        }
        else
        {
            for (Index i = 0; i < len; ++i)
            {
                ++low[events[i].key & 1023];
                ++high[(events[i].key >> 10) & 2047];
            }
        }
        offsets(low);
        for (Index i = 0; i < len; ++i)
        {
            tmp[low[events[i].key & 1023]++] = events[i];
        }
        if (diff < 1024)
        {
            return tmp;
        }
        offsets(high);
        for (Index i = 0; i < len; ++i)
        {
            events[high[(tmp[i].key >> 10) & 2047]++] = tmp[i];
        }
        return events;
    }

    // 値が2種類までなら、小さい値の個数だけで和も分かる。
    template <class T, class Iterator>
    static bool binary_values(std::span<const T> a, Iterator queries, std::vector<RangeCountSum> &out)
    {
        const auto first = a.front();
        const auto next = std::find_if(a.begin(), a.end(),
                                       [first](T x)
                                       {
                                           return x != first;
                                       });
        if (next == a.end())
        {
            for (Index i = 0; i < out.size(); ++i)
            {
                const auto [left, right, upper] = queries[i];
                const auto n = first <= upper ? static_cast<Index>(right - left) : 0;
                out[i] = {n, std::int64_t{n} * first};
            }
            return true;
        }
        const auto [low, high] = std::minmax(first, *next);
        if (!std::all_of(next, a.end(),
                         [=](T x)
                         {
                             return (x == low) | (x == high);
                         }))
        {
            return false;
        }
        auto count = std::make_unique_for_overwrite<Index[]>(a.size() + 1);
        count[0] = 0;
        for (Index i = 0; i < a.size(); ++i)
        {
            count[i + 1] = count[i] + (a[i] == low);
        }
        for (Index i = 0; i < out.size(); ++i)
        {
            const auto [left, right, upper] = queries[i];
            const auto small = count[right] - count[left];
            const auto x = low <= upper ? small : 0;
            const auto y = high <= upper ? static_cast<Index>(right - left) - small : 0;
            out[i] = {x + y, std::int64_t{x} * low + std::int64_t{y} * high};
        }
        return true;
    }

    // 配列と上限列がそれぞれ単調なら、どちらも小さい側から1回ずつ走査する。
    template <class T, class Iterator>
    static bool ordered(std::span<const T> a, Iterator queries, std::vector<RangeCountSum> &out)
    {
        const bool reverse = a.front() > a.back();
        if (reverse ? !std::is_sorted(a.rbegin(), a.rend()) : !std::is_sorted(a.begin(), a.end()))
        {
            return false;
        }
        const auto m = out.size();
        const bool backward = queries[0].upper > queries[m - 1].upper;
        const auto index = [=](std::size_t j)
        {
            return backward ? m - 1 - j : j;
        };
        for (std::size_t i = 1; i < m; ++i)
        {
            if (queries[index(i)].upper < queries[index(i - 1)].upper)
            {
                return false;
            }
        }
        auto prefix = std::make_unique_for_overwrite<std::int64_t[]>(a.size() + 1);
        prefix[0] = 0;
        std::size_t end = 0;
        for (std::size_t i = 0; i < m; ++i)
        {
            const auto id = index(i);
            auto [left, right, upper] = queries[id];
            while (end < a.size())
            {
                const auto value = a[reverse ? a.size() - 1 - end : end];
                if (value > upper)
                {
                    break;
                }
                prefix[end + 1] = prefix[end] + value;
                ++end;
            }
            if (reverse)
            {
                const auto l = a.size() - right;
                right = a.size() - left;
                left = l;
            }
            left = std::min(left, end);
            right = std::min(right, end);
            out[id] = {static_cast<Index>(right - left), prefix[right] - prefix[left]};
        }
        return true;
    }

    static constexpr Index kBoundCount = 16;

    // 上限が少数の連続した値なら各上限ごとに単純な前方和を作る。
    template <class T, class Iterator>
    static void few_bounds(std::span<const T> a, Iterator queries, std::vector<RangeCountSum> &out,
                           Index minimum)
    {
        std::array<Index, kBoundCount> counts{};
        for (Index i = 0; i < out.size(); ++i)
        {
            ++counts[key(queries[i].upper) - minimum];
        }
        offsets(counts);
        auto order = std::make_unique_for_overwrite<Index[]>(out.size());
        for (Index i = 0; i < out.size(); ++i)
        {
            order[counts[key(queries[i].upper) - minimum]++] = i;
        }
        auto prefix = std::make_unique_for_overwrite<RangeCountSum[]>(a.size() + 1);
        prefix[0] = {};
        Index start = 0;
        for (Index bin = 0; bin < counts.size(); ++bin)
        {
            if (start == counts[bin])
            {
                continue;
            }
            RangeCountSum sum{};
            for (Index j = 0; j < a.size(); ++j)
            {
                const bool take = key(a[j]) <= minimum + bin;
                sum.count += take;
                sum.sum += take ? a[j] : T{};
                prefix[j + 1] = sum;
            }
            for (; start < counts[bin]; ++start)
            {
                auto &item = out[order[start]];
                const auto l = prefix[item.count], r = prefix[item.sum];
                item = {r.count - l.count, r.sum - l.sum};
            }
        }
    }

    template <class T>
    static void sweep(const Event *events, Index len, Prefixes &tree, std::vector<RangeCountSum> &out)
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__))
        // 要素の位置または照会番号から、少し後に参照するデータを先読みする。
        // 葉は1要素あたりWordを1個、出力は照会あたりRangeCountSumを1個持つ。
        const std::byte *base[2] = {tree.leaf_bytes().data(), std::as_bytes(std::span(out)).data()};
#endif
        for (Index i = 0; i < len; ++i)
        {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__))
            if (len - i > 24)
            {
                const auto id = events[i + 24].id;
                const auto flag = id >> 31;
                constexpr std::size_t strides[] = {sizeof(Word), sizeof(RangeCountSum)};
                const auto offset = (id & (kQuery - 1)) * strides[flag];
                __builtin_prefetch(base[flag] + offset, 1);
            }
#endif
            const auto [x, id] = events[i];
            if (id < kQuery)
            {
                tree.add(id, x);
            }
            else
            {
                auto &item = out[id - kQuery];
                item = tree.range(item.count, static_cast<Index>(item.sum));
                item.sum += std::int64_t{item.count} * std::numeric_limits<T>::min();
            }
        }
    }

public:
    static Index checked_size(std::size_t size)
    {
        if (size >= kQuery)
        {
            throw std::length_error("offline_range_count_sum_leq: size");
        }
        return static_cast<Index>(size);
    }

    template <class T, class Iterator>
    static std::vector<RangeCountSum> solve(std::span<const T> a, Iterator queries, Index q)
    {
        const Index n = checked_size(a.size());
        std::vector<RangeCountSum> out;
        out.reserve(q);
        if (!q)
        {
            return out;
        }
        // 出力先は回答が決まるまで元の区間の両端を保持する。
        Word work = 0;
        Index minimum = ~Index{}, maximum = 0;
        for (Index i = 0; i < q; ++i)
        {
            const auto [left, right, upper] = queries[i];
#ifndef SKIP_RUNTIME_CHECKS
            if (left > right || right > n)
            {
                throw std::out_of_range("offline_range_count_sum_leq: invalid range");
            }
#endif
            work += right - left;
            minimum = std::min(minimum, key(upper));
            maximum = std::max(maximum, key(upper));
            out.push_back({static_cast<Index>(left), static_cast<std::int64_t>(right)});
        }

        if (work <= 12 * Word{n + q})
        {
            for (Index i = 0; i < q; ++i)
            {
                const auto [left, right, upper] = queries[i];
                RangeCountSum sum{};
                for (auto j = left; j < right; ++j)
                {
                    const bool take = a[j] <= upper;
                    sum.count += take;
                    sum.sum += take ? a[j] : T{};
                }
                out[i] = sum;
            }
            return out;
        }
        if (binary_values(a, queries, out) || ordered(a, queries, out)) [[unlikely]]
        {
            return out;
        }
        if (maximum - minimum < kBoundCount)
        {
            few_bounds(a, queries, out, minimum);
            return out;
        }

        const Buckets bucket(a, queries, q, minimum, maximum);
        std::array<Index, Buckets::kBins> counts{};
        for (const auto x : a)
        {
            ++counts[bucket(key(x))];
        }
        for (Index i = 0; i < q; ++i)
        {
            ++counts[bucket(key(queries[i].upper))];
        }
        const Index largest = offsets(counts);
        auto events = std::make_unique_for_overwrite<Event[]>(n + q);
        auto tmp = std::make_unique_for_overwrite<Event[]>(largest);
        for (Index i = 0; i < n; ++i)
        {
            const auto x = key(a[i]);
            events[counts[bucket(x)]++] = {x, i};
        }
        for (Index i = 0; i < q; ++i)
        {
            const auto x = key(queries[i].upper);
            events[counts[bucket(x)]++] = {x, i + kQuery};
        }
        Prefixes tree(n);
        Index start = 0;
        // 最大の上限が属する区分まで処理すれば、全照会への回答がそろう。
        for (const auto stop : std::span(counts).first(bucket(maximum) + 1))
        {
            if (start != stop)
            {
                const auto sorted = sort_bucket(events.get() + start, stop - start, tmp.get());
                sweep<T>(sorted, stop - start, tree, out);
                start = stop;
            }
        }
        return out;
    }
};
} // namespace detail

template <class Queries>
    requires std::ranges::sized_range<const Queries> && std::ranges::random_access_range<const Queries>
[[nodiscard]] std::vector<RangeCountSum> offline_range_count_sum_leq(
    std::span<const typename std::ranges::range_value_t<const Queries>::value_type> values,
    const Queries &queries)
{
    using Query = std::ranges::range_value_t<const Queries>;
    static_assert(std::same_as<Query, RangeUpperBoundQuery<typename Query::value_type>>);
    using Solver = detail::OfflineRangeCountSum;
    return Solver::solve(values, std::ranges::begin(queries),
                         Solver::checked_size(std::ranges::size(queries)));
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
