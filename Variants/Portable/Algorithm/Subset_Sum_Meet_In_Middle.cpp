// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Subset_Sum_Meet_In_Middle.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/subset_sum_meet_in_middle.md
//
// API一覧
// MeetInMiddleSubsetSum(weights): 44個以下の符号付き重みを前処理する。空集合も数える。
// 正の重みの総和と負の重みの総和は、それぞれint64_tで表現できること。
// select_max_at_most(limit): limit以下で最大の和と、選んだ元の添字を表す64ビットマスクを返す。該当なしならnullopt。
// count_at_most(limit), count_exact(target): 対応する部分集合の個数を返す。同じ重みでも添字が異なれば別に数える。
// nを重みの個数として、前処理・各照会はO(2^ceil(n/2))時間。保存領域はO(2^ceil(n/2))、照会の追加領域はO(1)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SUBSET_SUM_MEET_IN_MIDDLE_DEFINED
#define SIRKIT_SUBSET_SUM_MEET_IN_MIDDLE_DEFINED

class MeetInMiddleSubsetSum
{
public:
    struct Selection
    {
        std::int64_t sum;
        std::uint64_t mask;
    };

    explicit MeetInMiddleSubsetSum(std::span<const std::int64_t> weights)
        : data_(std::make_shared<const Data>(prepare(weights)))
    {
    }

    MeetInMiddleSubsetSum(const MeetInMiddleSubsetSum &) noexcept = default;
    MeetInMiddleSubsetSum &operator=(const MeetInMiddleSubsetSum &) noexcept = default;

    [[nodiscard]] std::optional<Selection> select_max_at_most(std::int64_t limit) const
    {
        const auto right_half = data_->right.view();
        auto last = right_half.size();
        std::optional<Selection> best;
        for (const auto &left : data_->left.view())
        {
            while (last != 0 && left.sum + right_half[last - 1].sum > limit) --last;
            if (last == 0)
            {
                break;
            }
            const auto &right = right_half[last - 1];
            const auto sum = left.sum + right.sum;
            const auto mask = left.mask | (std::uint64_t{right.mask} << data_->left_size);
            if (sum == limit)
            {
                return Selection{sum, mask};
            }
            if (!best || sum > best->sum)
            {
                best = Selection{sum, mask};
            }
        }
        return best;
    }

    [[nodiscard]] std::uint64_t count_at_most(std::int64_t limit) const
    {
        const auto right = data_->right.view();
        auto last = right.size();
        auto remaining = data_->right_count;
        std::uint64_t count = 0;
        for (const auto &left : data_->left.view())
        {
            while (last != 0 && left.sum + right[last - 1].sum > limit) remaining -= right[--last].count;
            if (last == 0) break;
            count += std::uint64_t{left.count} * remaining;
        }
        return count;
    }

    [[nodiscard]] std::uint64_t count_exact(std::int64_t target) const
    {
        const auto right = data_->right.view();
        auto last = right.size();
        std::uint64_t count = 0;
        for (const auto &left : data_->left.view())
        {
            while (last != 0 && left.sum + right[last - 1].sum > target) --last;
            if (last == 0) break;
            if (left.sum + right[last - 1].sum == target)
            {
                count += std::uint64_t{left.count} * right[last - 1].count;
                --last;
            }
        }
        return count;
    }

private:
    struct Entry
    {
        std::int64_t sum;
        std::uint32_t mask, count;
    };

    struct Half
    {
        std::unique_ptr<Entry[]> entries;
        std::size_t size, offset;

        std::span<const Entry> view() const { return {entries.get() + offset, size}; }
    };

    struct Data
    {
        Half left, right;
        std::size_t left_size;
        std::uint32_t right_count;
    };

    static constexpr std::size_t kMaxSize = 44;
    std::shared_ptr<const Data> data_;

    static Data prepare(std::span<const std::int64_t> weights)
    {
        if (weights.size() > kMaxSize)
        {
            throw std::length_error("MeetInMiddleSubsetSum: too many weights");
        }
        std::int64_t positive = 0;
        std::int64_t negative = 0;
        for (const auto weight : weights)
        {
            if (weight >= 0)
            {
                if (weight > std::numeric_limits<std::int64_t>::max() - positive)
                {
                    throw std::overflow_error("MeetInMiddleSubsetSum: positive sum overflows");
                }
                positive += weight;
            }
            else
            {
                if (weight < std::numeric_limits<std::int64_t>::min() - negative)
                {
                    throw std::overflow_error("MeetInMiddleSubsetSum: negative sum overflows");
                }
                negative += weight;
            }
        }
        const auto left_size = weights.size() / 2;
        return {make_half(weights.first(left_size)), make_half(weights.subspan(left_size)), left_size,
                std::uint32_t{1} << (weights.size() - left_size)};
    }

    static Half make_half(std::span<const std::int64_t> weights)
    {
        Half half{std::make_unique_for_overwrite<Entry[]>(std::size_t{1} << weights.size()), 1, 0};
        half.entries[0] = {0, 0, 1};
        std::int64_t total = 0;
        for (std::size_t i = 0; i < weights.size(); ++i)
        {
            auto *entries = half.entries.get() + half.offset;
            const auto weight = weights[i];
            total += weight;
            const auto bit = std::uint32_t{1} << i;
            auto a = half.size, b = half.size, dest = 2 * half.size;
            // 二列が離れていれば比較せず、前から順に対応する位置へ書く。
            if (entries[0].sum + weight > entries[a - 1].sum)
            {
                for (std::size_t j = 0; j < a; ++j)
                {
                    entries[a + j] = {entries[j].sum + weight, entries[j].mask | bit, entries[j].count};
                }
                half.size *= 2;
                continue;
            }
            if (entries[a - 1].sum + weight < entries[0].sum)
            {
                for (std::size_t j = 0; j < a; ++j)
                {
                    entries[a + j] = entries[j];
                    entries[j].sum += weight;
                    entries[j].mask |= bit;
                }
                half.size *= 2;
                continue;
            }
            // 和が全体の半分以上の項だけを末尾から作る。
            while (a != 0 && b != 0)
            {
                const auto x = entries[a - 1].sum;
                const auto y = entries[b - 1].sum + weight;
                const auto sum = std::max(x, y);
                if (sum < total - sum) break;
                if (x > y)
                {
                    entries[--dest] = entries[--a];
                }
                else
                {
                    auto entry = entries[--b];
                    entry.sum = y;
                    entry.mask |= bit;
                    if (x == y) entry.count += entries[--a].count;
                    entries[--dest] = entry;
                }
            }
            const auto end = 2 * half.size;
            // 補集合との対応で下半分を復元する。中央の和は既に全通りを数えた。
            const auto first = dest + (entries[dest].sum == total - entries[dest].sum);
            const auto gap = dest - (end - first);
            const auto all = 2 * bit - 1;
            for (auto j = first; j < end; ++j)
            {
                const auto entry = entries[j];
                entries[dest - 1 - (j - first)] = {total - entry.sum, all ^ entry.mask, entry.count};
            }
            // 圧縮で余った先頭を捨てる。offset + size は各段で高々2倍。
            half.offset += gap;
            half.size = end - gap;
        }
        return half;
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
