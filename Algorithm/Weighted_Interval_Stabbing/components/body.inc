#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#ifndef SIRKIT_WEIGHTED_INTERVAL_STABBING_DEFINED
#define SIRKIT_WEIGHTED_INTERVAL_STABBING_DEFINED

struct StabbingInterval
{
    int left;
    int right;
    std::int64_t weight;
};

struct IntervalStabbingResult
{
    std::int64_t weight;
    std::vector<int> points;
};

namespace reinsirk::detail
{
using StabbingState = std::optional<std::pair<std::int64_t, int>>;

inline StabbingState BestStabbingState(StabbingState a, StabbingState b) noexcept
{
    if (!a)
    {
        return b;
    }
    if (!b || a->first > b->first || (a->first == b->first && a->second < b->second))
    {
        return a;
    }
    return b;
}

inline StabbingState EmptyStabbingState() noexcept
{
    return std::nullopt;
}

inline std::int64_t AddStabbingWeight(std::int64_t weight, std::int64_t delta)
{
#ifndef SKIP_RUNTIME_CHECKS
    if ((delta > 0 && weight > std::numeric_limits<std::int64_t>::max() - delta) ||
        (delta < 0 && weight < std::numeric_limits<std::int64_t>::min() - delta))
    {
        throw std::overflow_error("maximize_interval_stabbing_weight: weight overflow");
    }
#endif
    return static_cast<std::int64_t>(static_cast<std::uint64_t>(weight) + static_cast<std::uint64_t>(delta));
}

inline StabbingState ApplyStabbingWeight(std::int64_t delta, StabbingState state)
{
    if (state)
    {
        state->first = AddStabbingWeight(state->first, delta);
    }
    return state;
}

inline std::int64_t EmptyStabbingWeight() noexcept
{
    return 0;
}

inline void CheckStabbingSize(int point_count)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (point_count < 0)
    {
        throw std::invalid_argument("maximize_interval_stabbing_weight: negative size");
    }
#endif
    if (point_count == std::numeric_limits<int>::max())
    {
        throw std::length_error("maximize_interval_stabbing_weight: too many states");
    }
}

inline void CheckStabbingInterval(int point_count, const StabbingInterval &interval)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (interval.left < 0 || interval.right < interval.left || interval.right > point_count)
    {
        throw std::invalid_argument("maximize_interval_stabbing_weight: invalid interval");
    }
#else
    (void)point_count;
    (void)interval;
#endif
}

struct StabbingEvents
{
    std::span<const StabbingInterval> intervals;
    std::vector<std::size_t> heads;
    std::vector<std::size_t> next;

    StabbingEvents(int point_count, std::span<const StabbingInterval> input)
        : intervals(input), heads(static_cast<std::size_t>(point_count) + 1, input.size()), next(input.size())
    {
        for (std::size_t i = 0; i < intervals.size(); ++i)
        {
            const auto &interval = intervals[i];
            CheckStabbingInterval(point_count, interval);
            if (interval.left == interval.right)
            {
                continue;
            }
            const auto end = static_cast<std::size_t>(interval.right);
            next[i] = heads[end];
            heads[end] = i;
        }
    }

    template <class Tree>
    void apply_at(int end, Tree &tree) const
    {
        // 右端に達した区間は、最後に選んだ点だけで取得の有無が決まる。
        for (auto i = heads[static_cast<std::size_t>(end)]; i != intervals.size(); i = next[i])
        {
            const auto &interval = intervals[i];
            tree.apply(interval.left + 1, end + 1, interval.weight);
        }
    }
};

inline std::vector<int> TraceStabbingPoints(int last, std::span<const int> previous)
{
    std::vector<int> points;
    for (int point = last; point != 0; point = previous[static_cast<std::size_t>(point)])
    {
        points.push_back(point - 1);
    }
    std::ranges::reverse(points);
    return points;
}

struct PenalizedStabbingState
{
    std::int64_t score;
    int count;
    int last;
};

using PenalizedStabbingChoice = std::optional<PenalizedStabbingState>;

template <bool PreferMore>
inline PenalizedStabbingChoice BestPenalizedStabbing(PenalizedStabbingChoice a, PenalizedStabbingChoice b) noexcept
{
    if (!a)
    {
        return b;
    }
    if (!b || a->score > b->score)
    {
        return a;
    }
    if (a->score < b->score)
    {
        return b;
    }
    const bool prefer_first = PreferMore ? a->count >= b->count : a->count <= b->count;
    return prefer_first ? a : b;
}

inline PenalizedStabbingChoice EmptyPenalizedStabbing() noexcept
{
    return std::nullopt;
}

inline PenalizedStabbingChoice ApplyPenalizedStabbingWeight(std::int64_t delta, PenalizedStabbingChoice state)
{
    if (state)
    {
        state->score += delta;
    }
    return state;
}

template <bool PreferMore>
inline PenalizedStabbingState RunPenalizedStabbing(
    const StabbingEvents &events, std::int64_t penalty, std::span<int> previous = {})
{
    const int states = static_cast<int>(events.heads.size());
    LazySegmentTree<PenalizedStabbingChoice, BestPenalizedStabbing<PreferMore>, EmptyPenalizedStabbing,
                 std::int64_t, ApplyPenalizedStabbingWeight, AddStabbingWeight, EmptyStabbingWeight> tree(states);
    tree.set(0, PenalizedStabbingState{0, 0, 0});
    for (int end = 1; end < states; ++end)
    {
        const auto best = *tree.all_prod();
        tree.set(end, PenalizedStabbingState{best.score - penalty, best.count + 1, end}); // 空集合が残るので best.score >= 0。
        if (!previous.empty())
        {
            previous[static_cast<std::size_t>(end)] = best.last;
        }
        events.apply_at(end, tree);
    }
    return *tree.all_prod();
}

// 区間に入る連続した2出現を両集合へ分け、2集合の罰金付き最適値を保つ。
inline std::vector<int> StabbingPointsWithCount(std::vector<int> low, std::vector<int> high, std::size_t count)
{
    std::vector<int> merged;
    while (low.size() != count && high.size() != count)
    {
        merged.clear();
        merged.reserve(low.size() + high.size());
        std::ranges::merge(low, high, std::back_inserter(merged));
        const bool choose_smaller = count <= merged.size() / 2;
        auto &points = choose_smaller ? high : low;
        points.clear();
        for (std::size_t i = choose_smaller ? 1 : 0; i < merged.size(); i += 2)
        {
            points.push_back(merged[i]);
        }
    }
    if (low.size() == count)
    {
        return low;
    }
    return high;
}
} // namespace reinsirk::detail

[[nodiscard]] inline IntervalStabbingResult maximize_interval_stabbing_weight(
    int point_count, std::span<const StabbingInterval> intervals)
{
    reinsirk::detail::CheckStabbingSize(point_count);
    const int states = point_count + 1;
    const reinsirk::detail::StabbingEvents events(point_count, intervals);
    LazySegmentTree<reinsirk::detail::StabbingState,
                 reinsirk::detail::BestStabbingState, reinsirk::detail::EmptyStabbingState,
                 std::int64_t, reinsirk::detail::ApplyStabbingWeight, reinsirk::detail::AddStabbingWeight,
                 reinsirk::detail::EmptyStabbingWeight> tree(states);
    tree.set(0, std::pair<std::int64_t, int>{0, 0});
    std::vector<int> previous(static_cast<std::size_t>(states));
    for (int end = 1; end <= point_count; ++end)
    {
        const auto [score, last] = *tree.all_prod();
        tree.set(end, std::pair{score, end});
        previous[static_cast<std::size_t>(end)] = last;
        events.apply_at(end, tree);
    }
    const auto [weight, last] = *tree.all_prod();
    return {weight, reinsirk::detail::TraceStabbingPoints(last, previous)};
}

[[nodiscard]] inline IntervalStabbingResult maximize_bounded_interval_stabbing_weight(
    int point_count, std::span<const StabbingInterval> intervals, int max_points)
{
    reinsirk::detail::CheckStabbingSize(point_count);
#ifndef SKIP_RUNTIME_CHECKS
    if (max_points < 0)
    {
        throw std::invalid_argument("maximize_bounded_interval_stabbing_weight: negative point limit");
    }
#endif
    std::int64_t total_weight = 0;
    std::vector<int> coordinates;
    for (const auto &interval : intervals)
    {
        reinsirk::detail::CheckStabbingInterval(point_count, interval);
#ifndef SKIP_RUNTIME_CHECKS
        if (interval.weight < 0)
        {
            throw std::invalid_argument("maximize_bounded_interval_stabbing_weight: negative weight");
        }
#endif
        if (interval.left != interval.right && interval.weight != 0)
        {
            total_weight = reinsirk::detail::AddStabbingWeight(total_weight, interval.weight);
            coordinates.push_back(interval.right - 1);
        }
    }
    if (max_points == 0 || coordinates.empty())
    {
        return {0, {}};
    }
    std::ranges::sort(coordinates);
    coordinates.erase(std::unique(coordinates.begin(), coordinates.end()), coordinates.end());
    std::vector<StabbingInterval> compressed;
    compressed.reserve(intervals.size());
    for (const auto &interval : intervals)
    {
        if (interval.left == interval.right || interval.weight == 0)
        {
            continue;
        }
        const auto left = std::ranges::lower_bound(coordinates, interval.left) - coordinates.begin();
        const auto right = std::ranges::lower_bound(coordinates, interval.right) - coordinates.begin();
        compressed.push_back({static_cast<int>(left), static_cast<int>(right), interval.weight});
    }
    const reinsirk::detail::StabbingEvents events(static_cast<int>(coordinates.size()), compressed);
    std::vector<int> previous(events.heads.size());
    auto least = reinsirk::detail::RunPenalizedStabbing<false>(events, 0, previous);
    auto weight = least.score;
    std::vector<int> points;
    if (least.count <= max_points)
    {
        points = reinsirk::detail::TraceStabbingPoints(least.last, previous);
    }
    else
    {
        std::int64_t low = 1, high = total_weight;
        while (low < high)
        {
            const auto penalty = std::midpoint(low, high);
            if (reinsirk::detail::RunPenalizedStabbing<false>(events, penalty).count <= max_points)
            {
                high = penalty;
            }
            else
            {
                low = penalty + 1;
            }
        }
        least = reinsirk::detail::RunPenalizedStabbing<false>(events, low, previous);
        points = reinsirk::detail::TraceStabbingPoints(least.last, previous);
        if (least.count < max_points)
        {
            const auto most = reinsirk::detail::RunPenalizedStabbing<true>(events, low, previous);
            points = reinsirk::detail::StabbingPointsWithCount(std::move(points),
                reinsirk::detail::TraceStabbingPoints(most.last, previous), static_cast<std::size_t>(max_points));
        }
        weight = least.score + low * max_points; // max_points 点での得点なので総重み以下。
    }
    for (auto &point : points)
    {
        point = coordinates[static_cast<std::size_t>(point)];
    }
    return {weight, std::move(points)};
}

#endif
