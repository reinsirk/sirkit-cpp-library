// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Range_Knapsack.cpp
// 参考（区間の分割と容量の配分）: https://atcoder.jp/contests/abc426/editorial/14152
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_knapsack.md
//
// API一覧
// RangeKnapsackItem{weight,value}: 重さはsize_t、価値はint64_t。重さ0や負の価値も可。
// RangeKnapsackQuery{left,right,capacity}: 0始まりの半開区間[left,right)と容量。全てsize_t。
// range_knapsack(items,queries): 区間内の各品物を高々1回選び、容量以下での最大価値を照会順に返す。
// 何も選ばない価値は0。最大価値がint64_tを超えればoverflow_error。
// 通常は不正な区間でout_of_range。SKIP_RUNTIME_CHECKSで省略。表の要素数が上限を超えればlength_error。
// 品数n、照会数q、最大容量K。時間O(1+(K+1)(n log(n+1)+q))、領域O(1+n+q+(K+1)min(n,q))。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_KNAPSACK_DEFINED
#define SIRKIT_RANGE_KNAPSACK_DEFINED

struct RangeKnapsackItem
{
    std::size_t weight;
    std::int64_t value;
};

struct RangeKnapsackQuery
{
    std::size_t left, right, capacity;
};

inline std::vector<std::int64_t> range_knapsack(std::span<const RangeKnapsackItem> items, std::span<const RangeKnapsackQuery> queries)
{
    if (queries.empty())
    {
        return {};
    }
    const auto n = items.size(), none = queries.size();
    // 累積和の桁上がりを別に持ち、区間外の和が上限を超えても差を正確に判定する。
    struct Sum
    {
        std::uintmax_t low;
        std::size_t high;

        void add(std::uintmax_t value)
        {
            low += value;
            high += low < value;
        }

        bool fits(Sum before, std::uintmax_t limit) const
        {
            return high - before.high == (low < before.low) && low - before.low <= limit;
        }
    };
    struct Totals
    {
        Sum weight, value, free_value;
    };
    std::unique_ptr<Totals[]> prefix;
    Totals sum{};
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    constexpr std::size_t kSmallCapacity = 7;
    std::vector<std::int64_t> result(queries.size());
    std::vector<std::size_t> heads(n, none);
    auto next = std::make_unique_for_overwrite<std::size_t[]>(queries.size());
    bool pending = false;
    for (std::size_t id = 0; id < queries.size(); ++id)
    {
        const auto [left, right, capacity] = queries[id];
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > n)
        {
            throw std::out_of_range("range_knapsack: invalid interval");
        }
#endif
        if (left == right)
        {
            continue;
        }
        if (right - left == 1)
        {
            const auto [weight, value] = items[left];
            result[id] = weight <= capacity ? std::max<std::int64_t>(0, value) : 0;
            continue;
        }
        // ごく小さな正の容量だけなら、累積和の準備を省いて直接表を作る。
        if (!prefix && (capacity == 0 || capacity >= kSmallCapacity))
        {
            prefix = std::make_unique_for_overwrite<Totals[]>(n + 1);
            prefix[0] = sum;
            for (std::size_t i = 0; i < n; ++i)
            {
                const auto [weight, value] = items[i];
                if (value > 0)
                {
                    sum.weight.add(weight);
                    sum.value.add(value);
                    if (weight == 0)
                    {
                        sum.free_value.add(value);
                    }
                }
                prefix[i + 1] = sum;
            }
        }
        // 容量0なら重さ0だけ、正の価値の品物すべてが入るならそれらをすべて選ぶ。
        if (capacity == 0 || (prefix && prefix[right].weight.fits(prefix[left].weight, capacity)))
        {
            const auto &a = prefix[left], &b = prefix[right];
            const auto from = capacity == 0 ? a.free_value : a.value;
            const auto to = capacity == 0 ? b.free_value : b.value;
            if (!to.fits(from, kMax))
            {
                throw std::overflow_error("range_knapsack: value exceeds int64_t");
            }
            result[id] = static_cast<std::int64_t>(to.low - from.low);
            continue;
        }
        // 両端の最上位の異なるビットが0から1に変わる位置で分ける。
        const auto half = std::bit_floor(left ^ (right - 1));
        const auto mid = (right - 1) & ~(half - 1);
        next[id] = std::exchange(heads[mid], id);
        pending = true;
    }
    if (!pending)
    {
        return result;
    }

    // 他の照会に合わせて広げた容量だけで上限を超えても、実際の答えには影響させない。
    constexpr std::uint64_t kOverflow = std::uint64_t{1} << 63;
    constexpr auto kMaxCells = std::numeric_limits<std::ptrdiff_t>::max() / sizeof(std::uint64_t);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
    // 正の価値の総和が収まれば、途中の各欄と左右の和も符号付き64ビットに収まる。
    const bool safe = prefix && sum.value.fits({}, kMax);
    const bool vectorized = safe && __builtin_cpu_supports("avx2");
    const auto update = [](std::uint64_t *dp, std::size_t width, std::size_t weight, std::uint64_t value) __attribute__((target("avx2")))
    {
        for (auto j = width; j > weight;)
        {
            --j;
            const auto take = static_cast<std::int64_t>(dp[j - weight] + value);
            dp[j] = std::max(static_cast<std::int64_t>(dp[j]), take);
        }
    };
    const auto join = [](const std::uint64_t *a, const std::uint64_t *b, std::size_t capacity) __attribute__((target("avx2")))
    {
        std::int64_t best = 0;
        for (std::size_t j = 0; j <= capacity; ++j)
        {
            best = std::max(best, static_cast<std::int64_t>(a[j] + b[capacity - j]));
        }
        return best;
    };
#endif
    prefix.reset();
    std::unique_ptr<std::uint64_t[]> table;
    std::size_t allocated = 0;
    std::vector<std::size_t> slot(n), ending(n, none);
    // 広い区間から順に処理し、大きな表を確保して後の狭い区間にも使う。
    for (auto half = std::bit_floor(n); half != 0; half >>= 1)
    {
        for (auto mid = half; mid < n; mid += 2 * half)
        {
            if (heads[mid] == none)
            {
                continue;
            }
            std::size_t first = mid, last = mid, limit = 0, rows = 1;
            for (auto id = heads[mid]; id != none;)
            {
                const auto [left, right, capacity] = queries[id];
                first = std::min(first, left);
                last = std::max(last, right);
                limit = std::max(limit, capacity);
                if (slot[left] == 0)
                {
                    slot[left] = rows++;
                }
                // 右半分の走査中に、右端に到達した照会だけを取り出す。
                const auto following = next[id];
                next[id] = std::exchange(ending[right - 1], id);
                id = following;
            }

            std::size_t bound = 0;
            for (auto i = first; i < last && bound < limit; ++i)
            {
                const auto [weight, value] = items[i];
                if (weight <= limit && value > 0)
                {
                    bound += std::min(weight, limit - bound);
                }
            }
            if (bound >= kMaxCells / rows)
            {
                throw std::length_error("range_knapsack: table too large");
            }
            const auto width = bound + 1;
            if (allocated < rows * width)
            {
                // 前の分割点で使った表は引き継がない。拡張時に新旧の表を同時に持たずに済む。
                table.reset();
                allocated = rows * width;
                table = std::make_unique_for_overwrite<std::uint64_t[]>(allocated);
            }
            auto *dp = table.get();
            const auto extend = [&](RangeKnapsackItem item)
            {
                if (item.value <= 0)
                {
                    return;
                }
                const auto value = static_cast<std::uint64_t>(item.value);
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
                if (vectorized && width >= 32)
                {
                    update(dp, width, item.weight, value);
                    return;
                }
#endif
                for (auto j = width; j > item.weight;)
                {
                    --j;
                    dp[j] = std::max(dp[j], std::min(kOverflow, dp[j - item.weight] + value));
                }
            };

            // 0行目を更新し、実際に照会される左端の行だけを保存する。
            std::fill_n(dp, width, 0);
            for (auto i = mid; i > first;)
            {
                extend(items[--i]);
                if (slot[i] != 0)
                {
                    std::copy_n(dp, width, dp + slot[i] * width);
                }
            }
            std::fill_n(dp, width, 0);
            for (auto i = mid; i < last; ++i)
            {
                extend(items[i]);
                for (auto id = ending[i]; id != none; id = next[id])
                {
                    const auto &query = queries[id];
                    const auto capacity = std::min(bound, query.capacity);
                    const auto *left = dp + slot[query.left] * width;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
                    if (vectorized && capacity >= kSmallCapacity)
                    {
                        result[id] = join(left, dp, capacity);
                        continue;
                    }
#endif
                    // 左側が上限未満なら、右側が上限に達しても和はuint64_tに収まる。
                    if (left[capacity] == kOverflow)
                    {
                        throw std::overflow_error("range_knapsack: value exceeds int64_t");
                    }
                    std::uint64_t best = 0;
                    for (std::size_t j = 0; j <= capacity; ++j)
                    {
                        best = std::max(best, left[j] + dp[capacity - j]);
                    }
                    if (best >= kOverflow)
                    {
                        throw std::overflow_error("range_knapsack: value exceeds int64_t");
                    }
                    result[id] = static_cast<std::int64_t>(best);
                }
                ending[i] = none;
            }
            std::fill_n(slot.data() + first, mid - first, 0);
        }
    }
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
