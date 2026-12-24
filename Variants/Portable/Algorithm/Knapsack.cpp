// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Knapsack.cpp
// 参考（Verify問題）: https://atcoder.jp/contests/dp/tasks/dp_e
// 参考（Verify問題）: https://yukicoder.me/problems/no/626
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/knapsack.md
//
// API一覧
// KnapsackItem {weight, value, count=1}: 重さ、非負の価値、選べる個数の上限。重さ0も可。
// maximize_knapsack(capacity,items): 合計重量capacity以下の最大価値を返す。
// maximize_exact_knapsack(target,items): 合計重量targetの最大価値。作れなければnullopt。
// 途中で作れる選択の価値の総和はint64_tに収める。超過はoverflow_error。
// 容量Wと品目数nに対して両方ともO((n+1)(W+1))時間・O(W+1)領域。
//
// [同梱の価値を添字にしたナップサック]
// [KnapsackByValue::Item] weight:uint64_t、value:size_t。各品物は1回まで選べる。0も可。
// KnapsackByValue(items): 価値を添字に最小重量を前計算する。n品、総価値VでO((n+1)(V+1))時間・O(V+1)領域。
// minimum_weight(value): 価値がちょうどvalueとなる最小重量。到達不能またはuint64_t外ならnullopt。O(1)。
// max_value(budget): 重量がbudget以下で選べる最大価値。O(log(V+2))。
// 何も選ばない価値・重量は0。V+1個の表を確保できること。
//
// [同梱の疎なナップサック]
// [SparseKnapsack::Item] weight,value: 非負uint64_t。各品物を1回まで選ぶ。
// SparseKnapsack(capacity,items): 容量以下の支配されない候補を前計算する。
// n品、処理iの直前にP_i候補ならO(n log(n+1)+ΣP_i)時間、O(n+max P_i)領域。実行時間は候補数に依存する。
// max_value([budget]): budget以下で可能な最大価値。既定はcapacity、budget<=capacity。O(log(P+1))。
// frontier(): 価値が正の候補をstd::span<const Item>で返す。重さ・価値が両方昇順。O(1)。
// 最終最適値がuint64_tを超えるなら構築時にoverflow_error。何も選ばない価値は0。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_KNAPSACK_BY_VALUE_DEFINED
#define SIRKIT_KNAPSACK_BY_VALUE_DEFINED
class KnapsackByValue
{
public:
    struct Item
    {
        std::uint64_t weight = 0;
        std::size_t value = 0;
    };

    explicit KnapsackByValue(std::span<const Item> items)
    {
        const auto max_value = min_weight_.max_size() - 1;
        std::size_t total = 0;
        for (const auto &item : items)
        {
            if (item.value > max_value - total)
            {
                throw std::length_error("KnapsackByValue: total value exceeds table capacity");
            }
            total += item.value;
        }
        min_weight_.resize(total + 1);
        min_weight_[0] = 0;
        std::size_t processed = 0;
        for (const auto &[weight, value] : items)
        {
            if (value == 0)
            {
                continue;
            }
            // 価値を降順に更新して、同じ品物の再利用を防ぐ。
            for (auto from = processed + 1; from-- != 0;)
            {
                const auto previous = min_weight_[from];
                if (!previous || weight > std::numeric_limits<std::uint64_t>::max() - *previous)
                {
                    continue;
                }
                const auto chosen = *previous + weight;
                auto &target = min_weight_[from + value];
                if (!target || chosen < *target)
                {
                    target = chosen;
                }
            }
            processed += value;
        }
        // より高い価値が同じか軽い重量で作れる候補を取り除く。
        for (auto value = total; value != 0; --value)
        {
            const auto weight = min_weight_[value];
            if (weight && (frontier_.empty() || *weight < frontier_.back().weight))
            {
                frontier_.push_back({*weight, value});
            }
        }
        std::reverse(frontier_.begin(), frontier_.end());
    }

    [[nodiscard]] std::optional<std::uint64_t> minimum_weight(std::size_t value) const noexcept
    {
        return value < min_weight_.size() ? min_weight_[value] : std::nullopt;
    }

    [[nodiscard]] std::size_t max_value(std::uint64_t budget) const noexcept
    {
        const auto it = std::upper_bound(frontier_.begin(), frontier_.end(), budget,
                                         [](std::uint64_t limit, const Item &item)
                                         {
                                             return limit < item.weight;
                                         });
        return it == frontier_.begin() ? 0 : std::prev(it)->value;
    }

private:
    std::vector<std::optional<std::uint64_t>> min_weight_;
    std::vector<Item> frontier_;
};
#endif

#ifndef SIRKIT_SPARSE_KNAPSACK_DEFINED
#define SIRKIT_SPARSE_KNAPSACK_DEFINED
class SparseKnapsack
{
public:
    struct Item
    {
        std::uint64_t weight = 0, value = 0;
    };

    SparseKnapsack(std::uint64_t capacity, std::span<const Item> items) : capacity_(capacity)
    {
        frontier_.push_back({0, 0});
        std::vector<Item> ordered;
        ordered.reserve(items.size());
        for (const auto &item : items)
        {
            if (item.weight <= capacity && item.value != 0)
            {
                ordered.push_back(item);
            }
        }
        std::sort(ordered.begin(), ordered.end(), [](const Item &a, const Item &b)
                  {
                      return a.weight > b.weight;
                  });
        std::vector<Item> buffer;
        for (const auto &item : ordered)
        {
            Extend(item, buffer);
        }
        if (frontier_.front().value == 0)
        {
            frontier_.erase(frontier_.begin());
        }
    }

    [[nodiscard]] std::uint64_t max_value(std::uint64_t budget) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (budget > capacity_)
        {
            throw std::out_of_range("SparseKnapsack: budget exceeds prepared capacity");
        }
#endif
        const auto it = UpperWeight(budget);
        return it == frontier_.begin() ? 0 : std::prev(it)->value;
    }

    [[nodiscard]] std::uint64_t max_value() const
    {
        return max_value(capacity_);
    }

    [[nodiscard]] std::span<const Item> frontier() const noexcept
    {
        return frontier_;
    }

private:
    std::uint64_t capacity_;
    std::vector<Item> frontier_;

    std::vector<Item>::const_iterator UpperWeight(std::uint64_t weight) const noexcept
    {
        return std::upper_bound(frontier_.begin(), frontier_.end(), weight,
                                [](std::uint64_t bound, const Item &item)
                                {
                                    return bound < item.weight;
                                });
    }

    void Extend(const Item &item, std::vector<Item> &buffer)
    {
        const auto limit = static_cast<std::size_t>(UpperWeight(capacity_ - item.weight) - frontier_.begin());
        if (item.value > std::numeric_limits<std::uint64_t>::max() - frontier_[limit - 1].value)
        {
            throw std::overflow_error("SparseKnapsack: feasible value exceeds uint64_t");
        }
        buffer.clear();
        const auto append = [&buffer](Item point)
        {
            if (buffer.empty())
            {
                buffer.push_back(point);
            }
            else if (point.value > buffer.back().value)
            {
                if (point.weight == buffer.back().weight)
                {
                    buffer.back().value = point.value;
                }
                else
                {
                    buffer.push_back(point);
                }
            }
        };
        const auto shifted = [&](std::size_t index)
        {
            return Item{frontier_[index].weight + item.weight, frontier_[index].value + item.value};
        };
        // 品物を選ぶ列と選ばない列を重さ順で併合し、重くて価値も低い点を落とす。
        std::size_t a = 0, b = 0;
        while (a < frontier_.size() && b < limit)
        {
            const auto choice = shifted(b);
            if (frontier_[a].weight < choice.weight)
            {
                append(frontier_[a++]);
            }
            else
            {
                append(choice);
                ++b;
            }
        }
        for (; a < frontier_.size(); ++a)
        {
            append(frontier_[a]);
        }
        for (; b < limit; ++b)
        {
            append(shifted(b));
        }
        frontier_.swap(buffer);
    }
};
#endif

#ifndef SIRKIT_KNAPSACK_DEFINED
#define SIRKIT_KNAPSACK_DEFINED
struct KnapsackItem
{
    std::size_t weight = 0;
    std::int64_t value = 0;
    std::size_t count = 1;
};

namespace detail
{
inline std::int64_t KnapsackAdd(std::int64_t base, std::int64_t value, std::size_t count)
{
    if (value == 0)
    {
        return base;
    }
    if (count > static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max() - base) / value))
    {
        throw std::overflow_error("knapsack: value does not fit in int64_t");
    }
    return base + static_cast<std::int64_t>(count) * value;
}

inline std::optional<std::int64_t> SolveKnapsack(std::size_t capacity, std::span<const KnapsackItem> items, bool exact)
{
    if (capacity >= std::vector<std::int64_t>().max_size())
    {
        throw std::length_error("knapsack: capacity exceeds storage limit");
    }
    std::int64_t zero_weight = 0;
    for (const auto &[weight, value, count] : items)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (value < 0)
        {
            throw std::invalid_argument("knapsack: value must be nonnegative");
        }
#endif
        if (weight == 0)
        {
            zero_weight = KnapsackAdd(zero_weight, value, count);
        }
    }
    std::vector<std::int64_t> best(capacity + 1, exact ? -1 : zero_weight);
    best[0] = zero_weight;
    struct Candidate
    {
        std::size_t step;
        std::int64_t base;
    };
    std::vector<Candidate> queue;
    for (const auto &[weight, value, count] : items)
    {
        if (count == 0 || weight == 0 || weight > capacity)
        {
            continue;
        }
        const auto limit = capacity / weight;
        if (count == 1)
        {
            for (std::size_t i = capacity + 1; i > weight;)
            {
                --i;
                if (best[i - weight] >= 0)
                {
                    best[i] = std::max(best[i], KnapsackAdd(best[i - weight], value, 1));
                }
            }
            continue;
        }
        if (count >= limit)
        {
            for (std::size_t i = weight; i <= capacity; ++i)
            {
                if (best[i - weight] >= 0)
                {
                    best[i] = std::max(best[i], KnapsackAdd(best[i - weight], value, 1));
                }
            }
            continue;
        }

        // 重さの剰余が同じ位置だけを回る。候補は交差しないので、後から並ぶ弱い候補を除ける。
        queue.resize(limit + 1);
        for (std::size_t residue = 0; residue < weight; ++residue)
        {
            const auto last = (capacity - residue) / weight;
            std::size_t begin = 0, end = 0;
            for (std::size_t step = 0; step <= last; ++step)
            {
                const auto i = residue + step * weight;
                if (begin < end && step - queue[begin].step > count)
                {
                    ++begin;
                }
                if (best[i] >= 0)
                {
                    while (begin < end)
                    {
                        const auto &back = queue[end - 1];
                        if (KnapsackAdd(back.base, value, step - back.step) > best[i])
                        {
                            break;
                        }
                        --end;
                    }
                    queue[end++] = {step, best[i]};
                }
                if (begin < end)
                {
                    best[i] = KnapsackAdd(queue[begin].base, value, step - queue[begin].step);
                }
            }
        }
    }
    if (best[capacity] < 0)
    {
        return std::nullopt;
    }
    return best[capacity];
}
}

inline std::int64_t maximize_knapsack(std::size_t capacity, std::span<const KnapsackItem> items)
{
    return *detail::SolveKnapsack(capacity, items, false);
}

inline std::optional<std::int64_t> maximize_exact_knapsack(std::size_t target, std::span<const KnapsackItem> items)
{
    return detail::SolveKnapsack(target, items, true);
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
