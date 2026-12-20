#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <vector>
#ifndef SIRKIT_POINT_SET_RANGE_FREQUENCY_DEFINED
#define SIRKIT_POINT_SET_RANGE_FREQUENCY_DEFINED

namespace reinsirk::detail
{
inline void CheckPointSetRangeFrequencySize(std::size_t size, std::size_t limit)
{
    if (size > limit)
    {
        throw std::length_error("PointSetRangeFrequency: too many values");
    }
}
} // namespace detail

template <std::integral T = std::int64_t>
class PointSetRangeFrequency
{
public:
    explicit PointSetRangeFrequency(std::span<const T> values)
    {
        // 添字0は空ノード。添字i+1は列の要素iに対応する。
        ::reinsirk::detail::CheckPointSetRangeFrequencySize(values.size(), std::numeric_limits<Index>::max() - 1);
        nodes_.reserve(values.size() + 1);
        nodes_.emplace_back();
        for (const auto value : values)
        {
            nodes_.emplace_back(value);
        }

        std::vector<Index> order(values.size());
        std::iota(order.begin(), order.end(), Index{1});
        std::sort(order.begin(), order.end(), [this](Index a, Index b)
                  {
                      return Less(a, b);
                  });
        root_ = Build(order);
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return nodes_.size() - static_cast<std::size_t>(!nodes_.empty());
    }

    [[nodiscard]] T get(std::size_t i) const
    {
        CheckIndex(i);
        return nodes_[i + 1].value;
    }

    void set(std::size_t i, T value)
    {
        CheckIndex(i);
        const auto item = static_cast<Index>(i + 1);
        auto &node = nodes_[item];
        if (node.value == value)
        {
            return;
        }

        root_ = Erase(root_, item);
        node = Node{value, 0, 0, 1, 1};
        root_ = Insert(root_, item);
    }

    [[nodiscard]] std::size_t count(std::size_t left, std::size_t right, T value) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size())
        {
            throw std::out_of_range("PointSetRangeFrequency: invalid range");
        }
#endif
        if (left == right)
        {
            return 0;
        }
        auto root = root_;
        while (root != 0)
        {
            const auto &node = nodes_[root];
            const std::size_t index = root - 1;
            if (node.value < value || (node.value == value && index < left))
            {
                root = node.right;
            }
            else if (node.value > value || index >= right)
            {
                root = node.left;
            }
            else
            {
                return 1 + nodes_[node.left].count - Rank(node.left, value, left) + Rank(node.right, value, right);
            }
        }
        return 0;
    }

private:
    using Index = std::uint32_t;

    struct Node
    {
        T value{};
        Index left = 0, right = 0, count = 0, height = 0;
    };

    std::vector<Node> nodes_;
    Index root_ = 0;

    void CheckIndex(std::size_t i) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (i >= size())
        {
            throw std::out_of_range("PointSetRangeFrequency: invalid index");
        }
#else
        (void)i;
#endif
    }

    bool Less(Index a, Index b) const
    {
        const auto a_value = nodes_[a].value;
        const auto b_value = nodes_[b].value;
        return a_value < b_value || (a_value == b_value && a < b);
    }

    void Pull(Index root)
    {
        auto &node = nodes_[root];
        const auto &left = nodes_[node.left];
        const auto &right = nodes_[node.right];
        node.count = left.count + right.count + 1;
        node.height = std::max(left.height, right.height) + 1;
    }

    Index RotateLeft(Index root)
    {
        auto &node = nodes_[root];
        const auto pivot = node.right;
        node.right = nodes_[pivot].left;
        nodes_[pivot].left = root;
        Pull(root);
        Pull(pivot);
        return pivot;
    }

    Index RotateRight(Index root)
    {
        auto &node = nodes_[root];
        const auto pivot = node.left;
        node.left = nodes_[pivot].right;
        nodes_[pivot].right = root;
        Pull(root);
        Pull(pivot);
        return pivot;
    }

    Index Balance(Index root)
    {
        Pull(root);
        auto &node = nodes_[root];
        const auto &left = nodes_[node.left];
        const auto &right = nodes_[node.right];
        if (left.height > right.height + 1)
        {
            if (nodes_[left.right].height > nodes_[left.left].height)
            {
                node.left = RotateLeft(node.left);
            }
            return RotateRight(root);
        }
        if (right.height > left.height + 1)
        {
            if (nodes_[right.left].height > nodes_[right.right].height)
            {
                node.right = RotateRight(node.right);
            }
            return RotateLeft(root);
        }
        return root;
    }

    Index Build(std::span<const Index> order)
    {
        if (order.empty())
        {
            return 0;
        }
        const auto middle = order.size() / 2;
        const auto root = order[middle];
        nodes_[root].left = Build(order.first(middle));
        nodes_[root].right = Build(order.subspan(middle + 1));
        Pull(root);
        return root;
    }

    Index Insert(Index root, Index item)
    {
        if (root == 0)
        {
            return item;
        }
        auto &node = nodes_[root];
        if (Less(item, root))
        {
            node.left = Insert(node.left, item);
        }
        else
        {
            node.right = Insert(node.right, item);
        }
        return Balance(root);
    }

    Index ExtractMinimum(Index root, Index &minimum)
    {
        auto &node = nodes_[root];
        if (node.left == 0)
        {
            minimum = root;
            return node.right;
        }
        node.left = ExtractMinimum(node.left, minimum);
        return Balance(root);
    }

    Index Erase(Index root, Index item)
    {
        auto &node = nodes_[root];
        if (root == item)
        {
            if (node.left == 0)
            {
                return node.right;
            }
            if (node.right == 0)
            {
                return node.left;
            }

            Index successor = 0;
            const auto new_right = ExtractMinimum(node.right, successor);
            nodes_[successor].left = node.left;
            nodes_[successor].right = new_right;
            return Balance(successor);
        }
        if (Less(item, root))
        {
            node.left = Erase(node.left, item);
        }
        else
        {
            node.right = Erase(node.right, item);
        }
        return Balance(root);
    }

    // (value, bound) より小さい (値,添字) の組を数える。
    std::size_t Rank(Index root, T value, std::size_t bound) const
    {
        std::size_t result = 0;
        while (root != 0)
        {
            const auto &node = nodes_[root];
            if (node.value < value || (node.value == value && root - 1 < bound))
            {
                result += nodes_[node.left].count + 1;
                root = node.right;
            }
            else
            {
                root = node.left;
            }
        }
        return result;
    }
};

template <std::integral T, class Allocator>
PointSetRangeFrequency(const std::vector<T, Allocator> &)
    -> PointSetRangeFrequency<T>;

template <std::integral T>
struct PointSetRangeFrequencyOperation
{
    std::size_t left, right;
    T value;
    bool is_assignment;

    static constexpr PointSetRangeFrequencyOperation set(std::size_t position, T value) noexcept
    {
        return {position, 0, value, true};
    }

    static constexpr PointSetRangeFrequencyOperation count(std::size_t left, std::size_t right, T value) noexcept
    {
        return {left, right, value, false};
    }
};

namespace reinsirk::detail
{
using PointFrequencyIndex = std::uint32_t;
inline constexpr auto kPointFrequencyInsert = std::numeric_limits<PointFrequencyIndex>::max();
inline constexpr auto kPointFrequencyErase = kPointFrequencyInsert - 1;

struct PointFrequencyEvent
{
    PointFrequencyIndex first, last, answer;

    [[nodiscard]] bool is_query() const noexcept { return answer < kPointFrequencyErase; }
};

class PointFrequencyBits
{
public:
    explicit PointFrequencyBits(std::size_t size) : words_(size / 64 + 1), tree_(words_.size() + 1) {}

    // 照会が多ければ、各ワードの手前の個数を直接引けるようにする。
    bool initialize(std::span<const PointFrequencyEvent> &events)
    {
        if (events.size() < words_.size())
        {
            return false;
        }
        const auto first = std::find_if(events.begin(), events.end(), [](const auto &event)
        {
            return event.answer != kPointFrequencyInsert;
        });
        const auto initial = static_cast<std::size_t>(first - events.begin());
        const auto remaining = events.subspan(initial);
        // 末尾までの書き換え量を操作数の定数倍に制限する。
        const auto budget = 64ULL * remaining.size() / words_.size();
        std::size_t changes = 0;
        bool prefix = true;
        for (const auto &event : remaining)
        {
            if (!event.is_query() && ++changes > budget)
            {
                prefix = false;
                break;
            }
        }
        if (!prefix && initial < words_.size())
        {
            return false;
        }
        for (const auto &event : events.first(initial))
        {
            words_[event.first / 64] |= mask(event.first);
        }
        events = remaining;
        if (prefix)
        {
            for (std::size_t i = 1; i < tree_.size(); ++i)
            {
                tree_[i] = tree_[i - 1] + std::popcount(words_[i - 1]);
            }
            return true;
        }
        // 挿入が十分続くので、ワードごとの個数から Fenwick 木を線形構築する。
        for (std::size_t i = 1; i < tree_.size(); ++i)
        {
            tree_[i] += std::popcount(words_[i - 1]);
            const auto parent = i + (i & -i);
            if (parent < tree_.size())
            {
                tree_[parent] += tree_[i];
            }
        }
        return false;
    }

    void run_prefix(std::span<const PointFrequencyEvent> remaining, std::vector<PointFrequencyIndex> &answers)
    {
        for (const auto &event : remaining)
        {
            if (event.is_query())
            {
                answers[event.answer] = tree_[event.last / 64] - tree_[event.first / 64]
                                        + partial(event.last) - partial(event.first);
            }
            else
            {
                const auto word = event.first / 64;
                words_[word] ^= mask(event.first);
                const auto delta = event.answer == kPointFrequencyInsert ? 1U : -1U;
                for (std::size_t i = word + 1; i < tree_.size(); ++i)
                {
                    tree_[i] += delta;
                }
            }
        }
    }

    void change(PointFrequencyIndex position, bool insert)
    {
        const std::size_t word = position / 64;
        words_[word] ^= mask(position);
        for (auto i = word + 1; i < tree_.size(); i += i & -i)
        {
            tree_[i] += insert ? PointFrequencyIndex{1} : PointFrequencyIndex(-1);
        }
    }

    [[nodiscard]] PointFrequencyIndex count(PointFrequencyIndex left, PointFrequencyIndex right) const
    {
        auto result = static_cast<PointFrequencyIndex>(partial(right) - partial(left));
        left /= 64;
        right /= 64;
        for (; right != 0; right &= right - 1)
        {
            result += tree_[right];
        }
        for (; left != 0; left &= left - 1)
        {
            result -= tree_[left];
        }
        return result;
    }

    void clear_touched(std::span<const PointFrequencyEvent> events)
    {
        if (events.size() >= words_.size() / 8)
        {
            std::ranges::fill(words_, 0);
            std::ranges::fill(tree_, 0);
            return;
        }
        // Every position that was ever set occurs in an insertion event.
        // Repeatedly clearing the affected Fenwick cells is harmless.
        for (const auto &event : events)
        {
            if (event.answer == kPointFrequencyInsert)
            {
                const auto word = event.first / 64;
                words_[word] = 0;
                for (std::size_t i = word + 1; i < tree_.size(); i += i & -i)
                {
                    tree_[i] = 0;
                }
            }
        }
    }

private:
    static std::uint64_t mask(PointFrequencyIndex position) noexcept
    {
        return std::uint64_t{1} << (position % 64);
    }

    int partial(PointFrequencyIndex position) const noexcept
    {
        return std::popcount(words_[position / 64] & (mask(position) - 1));
    }

    std::vector<std::uint64_t> words_;
    std::vector<PointFrequencyIndex> tree_;
};

inline void PointFrequencyRun(std::span<const PointFrequencyEvent> events, std::vector<PointFrequencyIndex> &answers,
                              PointFrequencyBits &bits)
{
    constexpr std::size_t kSmallGroup = 160;
    if (events.size() <= kSmallGroup)
    {
        std::array<PointFrequencyIndex, kSmallGroup> present;
        std::size_t count = 0;
        for (const auto &event : events)
        {
            if (event.is_query())
            {
                PointFrequencyIndex answer = 0;
                for (std::size_t i = 0; i < count; ++i)
                {
                    const auto offset = static_cast<PointFrequencyIndex>(present[i] - event.first);
                    answer += offset < event.last - event.first;
                }
                answers[event.answer] = answer;
            }
            else if (event.answer == kPointFrequencyInsert)
            {
                present[count++] = event.first;
            }
            else
            {
                const auto it = std::find(present.begin(), present.begin() + count, event.first);
                *it = present[--count];
            }
        }
        return;
    }

    const auto last = std::find_if(events.rbegin(), events.rend(), [](const auto &event) { return event.is_query(); }).base();
    const auto needed = events.first(static_cast<std::size_t>(last - events.begin()));
    auto remaining = needed;
    if (bits.initialize(remaining))
    {
        bits.run_prefix(remaining, answers);
        bits.clear_touched(needed);
        return;
    }
    for (const auto &event : remaining)
    {
        if (event.is_query())
        {
            answers[event.answer] = bits.count(event.first, event.last);
        }
        else
        {
            bits.change(event.first, event.answer == kPointFrequencyInsert);
        }
    }
    bits.clear_touched(needed);
}
} // namespace reinsirk::detail

template <std::integral T>
[[nodiscard]] std::vector<std::uint32_t> point_set_range_frequencies(
    std::span<const T> values, std::span<const PointSetRangeFrequencyOperation<T>> operations)
{
    using reinsirk::detail::CheckPointSetRangeFrequencySize;
    using reinsirk::detail::kPointFrequencyErase;
    using reinsirk::detail::kPointFrequencyInsert;
    using reinsirk::detail::PointFrequencyBits;
    using reinsirk::detail::PointFrequencyEvent;
    using reinsirk::detail::PointFrequencyIndex;
    using reinsirk::detail::PointFrequencyRun;
    using Index = PointFrequencyIndex;
    constexpr auto limit = kPointFrequencyErase - 1;
    CheckPointSetRangeFrequencySize(values.size(), limit);
    CheckPointSetRangeFrequencySize(operations.size(), (limit - values.size()) / 2);

    std::size_t query_count = 0;
    for (const auto &operation : operations)
    {
        if (operation.is_assignment)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (operation.left >= values.size())
            {
                throw std::out_of_range("point_set_range_frequencies: invalid index");
            }
#endif
        }
        else
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (operation.left > operation.right || operation.right > values.size())
            {
                throw std::out_of_range("point_set_range_frequencies: invalid range");
            }
#endif
            ++query_count;
        }
    }
    if (query_count == 0)
    {
        return {};
    }
    // ごく短い列では、値ごとに操作を分類するより直接数える方が軽い。
    if (values.size() <= 16)
    {
        std::vector<T> current(values.begin(), values.end());
        std::vector<Index> answers;
        answers.reserve(query_count);
        for (const auto &operation : operations)
        {
            if (operation.is_assignment)
            {
                current[operation.left] = operation.value;
            }
            else
            {
                answers.push_back(static_cast<Index>(std::count(current.begin() + operation.left,
                                                                current.begin() + operation.right, operation.value)));
            }
        }
        return answers;
    }
    const bool only_queried_values = query_count < (values.size() + operations.size()) / 2;
    HashMap<T, Index> keys(only_queried_values ? query_count : values.size() + operations.size());
    std::vector<Index> saved(operations.size());
    std::vector<Index> offsets(1);
    std::vector<Index> current(values.size());
    const auto id = [&](T value)
    {
        const auto [position, inserted] = keys.try_emplace(value, static_cast<Index>(keys.size()));
        if (inserted)
        {
            offsets.push_back(0);
        }
        return position->second;
    };
    if (only_queried_values)
    {
        for (std::size_t i = 0; i < operations.size(); ++i)
        {
            if (!operations[i].is_assignment)
            {
                saved[i] = id(operations[i].value);
            }
        }
    }
    const auto classify = [&](T value)
    {
        return only_queried_values ? keys.get_or_default(value, kPointFrequencyInsert) : id(value);
    };
    const auto record = [&](Index key)
    {
        if (key != kPointFrequencyInsert)
        {
            ++offsets[key + 1];
        }
    };
    for (Index i = 0; i < current.size(); ++i)
    {
        current[i] = classify(values[i]);
        record(current[i]);
    }

    for (std::size_t i = 0; i < operations.size(); ++i)
    {
        const auto &operation = operations[i];
        if (operation.is_assignment)
        {
            const auto position = static_cast<Index>(operation.left);
            const auto next = classify(operation.value);
            saved[i] = kPointFrequencyErase; // 同じ分類への代入は巻き戻しも不要。
            if (current[position] != next)
            {
                saved[i] = current[position];
                record(current[position]);
                current[position] = next;
                record(next);
            }
        }
        else
        {
            if (operation.left == operation.right)
            {
                saved[i] = kPointFrequencyInsert;
            }
            else if (!only_queried_values)
            {
                saved[i] = keys.get_or_default(operation.value, kPointFrequencyInsert);
            }
            // まだ一度も現れていない値の答えは初期値の 0 のまま。
            if (saved[i] != kPointFrequencyInsert && offsets[saved[i] + 1] == 0)
            {
                saved[i] = kPointFrequencyInsert;
            }
            record(saved[i]);
        }
    }

    // 累積した末尾から逆順に詰める。代入を戻すたびに current が一つ前の状態になる。
    std::partial_sum(offsets.begin(), offsets.end(), offsets.begin());
    auto queries = static_cast<Index>(query_count);
    std::vector<Index> answers(queries);
    if (offsets.back() == 0)
    {
        return answers;
    }
    auto grouped = std::make_unique_for_overwrite<PointFrequencyEvent[]>(offsets.back());
    const auto prepend = [&](Index key, PointFrequencyEvent event)
    {
        if (key != kPointFrequencyInsert)
        {
            grouped[--offsets[key + 1]] = event;
        }
    };
    const auto total = offsets.back();
    for (std::size_t i = operations.size(); i-- > 0;)
    {
        const auto &operation = operations[i];
        const auto left = static_cast<Index>(operation.left);
        const auto key = saved[i];
        if (!operation.is_assignment)
        {
            prepend(key, {left, static_cast<Index>(operation.right), --queries});
        }
        else if (key != kPointFrequencyErase)
        {
            prepend(current[left], {left, 0, kPointFrequencyInsert});
            prepend(key, {left, 0, kPointFrequencyErase});
            current[left] = key;
        }
    }
    for (Index i = static_cast<Index>(current.size()); i-- > 0;)
    {
        prepend(current[i], {i, 0, kPointFrequencyInsert});
    }
    offsets.push_back(total);
    PointFrequencyBits bits(values.size());
    const std::span<const PointFrequencyEvent> grouped_events(grouped.get(), total);
    for (std::size_t i = 1; i + 1 < offsets.size(); ++i)
    {
        PointFrequencyRun(grouped_events.subspan(offsets[i], offsets[i + 1] - offsets[i]), answers, bits);
    }
    return answers;
}

#endif
