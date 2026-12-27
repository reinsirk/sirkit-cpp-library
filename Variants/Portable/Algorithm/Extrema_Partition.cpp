// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Extrema_Partition.cpp
// 参考（単調スタックと区間加算）: https://atcoder.jp/contests/abc480/editorial/27153
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/extrema_partition.md
//
// API一覧
// ExtremaPartition{cost,boundaries}: 最小費用と、0とnを含む半開区間の境界列。
// minimum_extrema_partition(values,min_length,max_length,max_cost,min_cost,penalty=0):
// 各区間の長さをmin_length以上max_length以下として、max_cost(最大値)+min_cost(最小値)+penaltyの総和を最小化。
// std::optional<ExtremaPartition>を返す。分割不能ならnullopt。空列は費用0、境界列{0}。
// 同じ費用なら、末尾から見て最初に異なる境界が小さい分割を選ぶ。
// valuesにはstd::sizeと添字で読める列を渡す。両関数はint64_tを受け取り、同じ値には同じ費用を返す。
// 列の要素と両関数の戻り値には、値域がint64_tに収まる整数型を使う。最小費用がint64_tに収まらないとoverflow_error。
// 1<=min_length<=max_lengthに反するとinvalid_argument。内部配列の上限を超えるとlength_error。
// 列の長さをnとし、長さの取得・要素参照・両関数がO(1)ならO(1+n log(n+1))時間・O(n+1)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_EXTREMA_PARTITION_DEFINED
#define SIRKIT_EXTREMA_PARTITION_DEFINED

struct ExtremaPartition
{
    std::int64_t cost;
    std::vector<std::size_t> boundaries;
};

namespace detail
{
struct ExtremaPartitionDP
{
    using Cost = std::int64_t;
    template <std::integral T>
    static Cost integer(T value)
    {
        static_assert(std::numeric_limits<T>::digits <= std::numeric_limits<Cost>::digits);
        return value;
    }

    // 途中の和は64ビットを超えてもよい。到達不能な候補は2^125に費用を加えた値で区別する。
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
    using Wide = __int128_t;
    static constexpr Wide infinity()
    {
        return Wide{1} << 125;
    }
#else
    // high * 2^64 + low。下位語の桁上がりと借りを上位語に反映する。
    struct Wide
    {
        Cost high;
        std::uint64_t low;

        constexpr Wide(Cost x = 0)
            : high(-(x < 0)), low(static_cast<std::uint64_t>(x))
        {
        }
        constexpr Wide(Cost h, std::uint64_t l)
            : high(h), low(l)
        {
        }
        auto operator<=>(const Wide &) const = default;
        explicit operator Cost() const
        {
            return static_cast<Cost>(low);
        }
        Wide operator+(Wide b) const
        {
            const auto sum = low + b.low;
            return {high + b.high + (sum < low), sum};
        }
        Wide operator-(Wide b) const
        {
            return {high - b.high - (low < b.low), low - b.low};
        }
    };
    static constexpr Wide infinity()
    {
        return {Cost{1} << 61, 0};
    }
#endif

    static Cost narrow(Wide cost)
    {
        const auto answer = static_cast<Cost>(cost);
        if (Wide(answer) != cost)
        {
            throw std::overflow_error("minimum_extrema_partition: cost overflow");
        }
        return answer;
    }

    struct Choice
    {
        Wide cost;
        std::size_t start;
    };

    static void validate(std::size_t n, std::size_t min_length, std::size_t max_length)
    {
        if (min_length == 0 || min_length > max_length)
        {
            throw std::invalid_argument("minimum_extrema_partition: invalid lengths");
        }
        // 1区間に3項、区間加算は全体で2n回以下。符号付き128ビットに十分な余裕を残す。
        constexpr auto limit = std::min<std::uintmax_t>(std::uint64_t{1} << 56, std::vector<Choice>{}.max_size() / 4);
        if (n > limit)
        {
            throw std::length_error("minimum_extrema_partition: too many values");
        }
    }

    // 左から順に結合する。同じ費用なら左側の境界を選ぶ。
    static Choice best(Choice a, Choice b)
    {
        return b.cost < a.cost ? b : a;
    }

    static constexpr std::size_t kBlock = 8;
    static constexpr std::size_t kShort = 32;

    // 8要素を1葉とする。rawは各候補、treeは節点の最良候補。
    // いずれも祖先のlazyと全体に共通なoffsetを含めずに持つ。
    std::size_t base;
    std::unique_ptr<Wide[]> raw;
    std::unique_ptr<Choice[]> tree;
    std::vector<Wide> lazy;
    std::array<Choice, std::numeric_limits<std::size_t>::digits> prefix{};
    std::size_t clean{};
    Wide offset{};

    explicit ExtremaPartitionDP(std::size_t n)
        : base(std::bit_ceil((n + kBlock - 1) / kBlock)),
          raw(std::make_unique_for_overwrite<Wide[]>(n)),
          tree(std::make_unique_for_overwrite<Choice[]>(2 * base)), lazy(2 * base)
    {
    }

    void pull(std::size_t u)
    {
        tree[u] = best(tree[2 * u], tree[2 * u + 1]);
        tree[u].cost = tree[u].cost + lazy[u];
    }

    void apply(std::size_t u, Wide delta)
    {
        tree[u].cost = tree[u].cost + delta;
        lazy[u] = lazy[u] + delta;
    }

    Choice scan(std::size_t first, std::size_t last) const
    {
        Choice result{raw[first], first};
        for (auto i = first + 1; i < last; ++i)
        {
            if (raw[i] < result.cost)
            {
                result = {raw[i], i};
            }
        }
        return result;
    }

    // 右端が埋まった節点だけ作る。未完成の節点はlazyが常に0で、treeを読まない。
    void append(Choice choice)
    {
        const auto i = choice.start;
        raw[i] = choice.cost - offset;
        if ((i + 1) % kBlock)
        {
            return;
        }
        auto u = base + i / kBlock;
        tree[u] = scan(i + 1 - kBlock, i + 1);
        while (u > 1 && (u & 1))
        {
            u >>= 1;
            pull(u);
        }
    }

    void add(std::size_t first, std::size_t last, std::size_t count, Wide delta)
    {
        // 左端からの加算は全体に反映し、右に残る部分で差し引く。
        if (first == 0)
        {
            offset = offset + delta;
            if (last == count)
            {
                return;
            }
            first = last;
            last = count;
            delta = Wide{0} - delta;
        }
        clean = std::min(first / kBlock, clean);
        const auto full = count / kBlock;
        const auto a = base + first / kBlock;
        const auto b = base + last / kBlock;
        // 葉を部分的に変更するときだけ個々の値に加える。
        auto partial = [&](std::size_t x, std::size_t y)
        {
            for (auto i = x; i < y; ++i)
            {
                raw[i] = raw[i] + delta;
            }
            const auto block = x / kBlock;
            if (block < full)
            {
                const auto u = base + block;
                tree[u] = scan(block * kBlock, (block + 1) * kBlock);
                tree[u].cost = tree[u].cost + lazy[u];
            }
        };
        // 境界をまたぐ最下段の親から、完成済みの祖先までを再計算する。
        auto rebuild = [&](std::size_t endpoint, bool inside)
        {
            const auto h = inside ? 1 : std::countr_zero(endpoint) + 1;
            auto u = endpoint >> h, end = (base + full) >> h;
            for (; u < end; u >>= 1, end >>= 1)
            {
                pull(u);
            }
        };
        if (a == b)
        {
            partial(first, last);
            rebuild(a, true);
            return;
        }
        if (first % kBlock)
        {
            partial(first, (first / kBlock + 1) * kBlock);
        }
        if (last % kBlock)
        {
            partial(last / kBlock * kBlock, last);
        }
        auto l = a + (first % kBlock != 0), r = b;
        for (; l < r; l >>= 1, r >>= 1)
        {
            if (l & 1)
            {
                apply(l++, delta);
            }
            if (r & 1)
            {
                apply(--r, delta);
            }
        }
        rebuild(a, first % kBlock != 0);
        rebuild(b, last % kBlock != 0);
    }

    // 完成した葉の数を2のべきの和で表し、長い区間から順に結合する。
    // prefix[k]は前回の長さ2^kの区間までの最良候補。cleanは先頭から続く未変更の葉数。
    Choice all(std::size_t count)
    {
        const auto blocks = count / kBlock;
        const auto h = std::bit_width(blocks ^ clean);
        // 共通の上位ビットに当たる区間は前回と同じなので、そこまでの結果を再利用できる。
        auto covered = (blocks >> h) << h;
        Choice result = covered ? prefix[std::countr_zero(covered)] : Choice{infinity() + infinity(), 0};
        while (covered < blocks)
        {
            const auto k = std::bit_width(blocks - covered) - 1;
            result = best(result, tree[(base + covered) >> k]);
            prefix[k] = result;
            covered += std::size_t{1} << k;
        }
        clean = blocks;
        if (count % kBlock)
        {
            result = best(result, scan(blocks * kBlock, count));
        }
        result.cost = result.cost + offset;
        return result;
    }

    Choice query(std::size_t first, std::size_t last, std::size_t count)
    {
        if (first == 0 && last == count)
        {
            return all(count);
        }
        // 両端の葉を直接確認し、共通の祖先に向かって兄弟の最良候補と親の加算分を取り込む。
        auto l = base + first / kBlock, r = base + (last - 1) / kBlock;
        auto a = scan(first, std::min(last, (first / kBlock + 1) * kBlock));
        auto b = scan(std::max(first, (last - 1) / kBlock * kBlock), last);
        a.cost = a.cost + lazy[l];
        b.cost = b.cost + lazy[r];
        auto end = base + count / kBlock;
        while ((l ^ r) > 1)
        {
            if (!(l & 1))
            {
                a = best(a, tree[l + 1]);
            }
            if (r & 1)
            {
                b = best(tree[r - 1], b);
            }
            l >>= 1;
            r >>= 1;
            end >>= 1;
            a.cost = a.cost + lazy[l];
            b.cost = b.cost + lazy[r];
        }
        auto result = best(a, b);
        for (l >>= 1, end >>= 1; l < end; l >>= 1, end >>= 1)
        {
            result.cost = result.cost + lazy[l];
        }
        result.cost = result.cost + offset;
        return result;
    }

    struct Sample
    {
        Cost value, upper, lower;
    };

    // 長さの上限が小さいときは左端を直接調べる。各要素の費用を求めるのは1回だけ。
    template <class Read>
    static Wide short_cost(std::span<std::size_t> previous, std::size_t min_length, std::size_t max_length, Read read, Cost penalty)
    {
        struct Item
        {
            Wide prefix;
            Sample sample;
        };
        std::array<Item, kShort> ring;
        Wide cost = 0;
        for (std::size_t r = 1; r < previous.size(); ++r)
        {
            auto &item = ring[(r - 1) % kShort];
            item = {cost, read(r - 1)};
            if (r < min_length)
            {
                cost = infinity();
                continue;
            }
            const auto *high = &item.sample, *low = &item.sample;
            Choice answer{infinity() + infinity(), 0};
            const auto left = r > max_length ? r - max_length : 0;
            for (auto j = r; j > left;)
            {
                --j;
                const auto &point = ring[j % kShort];
                if (point.sample.value > high->value)
                {
                    high = &point.sample;
                }
                if (point.sample.value < low->value)
                {
                    low = &point.sample;
                }
                if (j <= r - min_length)
                {
                    const auto candidate = point.prefix + high->upper + low->lower + penalty;
                    if (candidate <= answer.cost)
                    {
                        answer = {candidate, j};
                    }
                }
            }
            cost = answer.cost;
            previous[r] = answer.start;
        }
        return cost;
    }

    struct Group
    {
        Cost cost;
        std::size_t first;
    };

    template <class Values, class Read>
    Wide solve(const Values &values, std::span<std::size_t> previous, std::size_t min_length, std::size_t max_length, Read read, Cost penalty)
    {
        std::vector<Group> high, low;
        Wide cost = 0;
        for (std::size_t i = 0; i + 1 < previous.size(); ++i)
        {
            const auto [x, max_fee, min_fee] = read(i);
            // 各グループの極値はその右端の要素。変更前の費用との差だけをまとめて加算する。
            auto update = [&](auto &stack, auto obsolete, Cost fee)
            {
                auto last = i;
                while (!stack.empty() && obsolete(integer(values[last - 1])))
                {
                    const auto group = stack.back();
                    stack.pop_back();
                    if (fee != group.cost)
                    {
                        add(group.first, last, i, Wide(fee) - group.cost);
                    }
                    last = group.first;
                }
                stack.push_back({fee, last});
            };
            if (i == 0 || x != integer(values[i - 1]))
            {
                const auto smaller = [x](Cost y)
                {
                    return y <= x;
                };
                const auto larger = [x](Cost y)
                {
                    return y >= x;
                };
                update(high, smaller, max_fee);
                update(low, larger, min_fee);
            }

            // 長さ1も許すなら先に追加する。下限が2で上限に届くまでは、追加前の全体を照会できる。
            const Choice next{cost + max_fee + min_fee + penalty, i};
            const auto r = i + 1;
            if (min_length == 1)
            {
                append(next);
            }
            if (r < min_length)
            {
                cost = infinity();
            }
            else
            {
                const auto result = query(r > max_length ? r - max_length : 0, r - min_length + 1, i + (min_length == 1));
                previous[r] = result.start;
                cost = result.cost;
            }
            if (min_length > 1)
            {
                append(next);
            }
        }
        return cost;
    }
};
} // namespace detail

template <class Values, class MaxCost, class MinCost>
[[nodiscard]] std::optional<ExtremaPartition> minimum_extrema_partition(
    const Values &values, std::size_t min_length, std::size_t max_length,
    MaxCost max_cost, MinCost min_cost, std::int64_t penalty = 0)
{
    using DP = detail::ExtremaPartitionDP;
    using Wide = DP::Wide;
    const std::size_t n = std::size(values);
    DP::validate(n, min_length, max_length);
    if (n == 0)
    {
        return ExtremaPartition{0, {0}};
    }
    // 区間数の下限ceil(n/max_length)が上限floor(n/min_length)を超えるか調べる。
    if ((n - 1) / max_length >= n / min_length)
    {
        return std::nullopt;
    }

    // 全区間が同じ長さに固定される場合と、1区間しか取れない場合。
    if (min_length == max_length || n / min_length == 1)
    {
        Wide cost = 0;
        const auto length = min_length == max_length ? min_length : n;
        ExtremaPartition result{0, {}};
        result.boundaries.reserve(n / length + 1);
        for (std::size_t i = 0; i < n; i += length)
        {
            result.boundaries.push_back(i);
            auto low = DP::integer(values[i]), high = low;
            for (auto j = i + 1; j < i + length; ++j)
            {
                const auto x = DP::integer(values[j]);
                low = std::min(low, x);
                high = std::max(high, x);
            }
            cost = cost + DP::integer(max_cost(high)) + DP::integer(min_cost(low)) + penalty;
        }
        result.boundaries.push_back(n);
        result.cost = DP::narrow(cost);
        return result;
    }

    auto read = [&](std::size_t i)
    {
        const auto x = DP::integer(values[i]);
        return DP::Sample{x, DP::integer(max_cost(x)), DP::integer(min_cost(x))};
    };
    auto storage = std::make_unique_for_overwrite<std::size_t[]>(n + 1);
    const std::span previous(storage.get(), n + 1);
    const auto cost = max_length <= DP::kShort ? DP::short_cost(previous, min_length, max_length, read, penalty)
                                               : DP(n).solve(values, previous, min_length, max_length, read, penalty);
    ExtremaPartition result{DP::narrow(cost), {n}};
    for (auto r = n; r > 0;)
    {
        r = previous[r];
        result.boundaries.push_back(r);
    }
    std::reverse(result.boundaries.begin(), result.boundaries.end());
    return result;
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
