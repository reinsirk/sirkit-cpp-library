// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Interval_Scheduling.cpp
// 参考（次の区間の選び方）: https://www.utpc.jp/2012/slides/intervalQuery.pdf
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/interval_scheduling.md
//
// API一覧
// ScheduleInterval{left,right,weight=1}: 空でない半開区間[left,right)。端点と重みはint64_t。
// interval_schedule_max_count(intervals): 重ならない区間を最大個数選び、元の添字を時刻順で返す。重みは使わない。
// interval_schedule_max_weight(intervals): 重みの総和を最大化し、総和weightと元の添字列indicesを返す。
// どちらも0個を選べる。端点で接する区間は選べる。複数解があればそのうちの一つ。
// 64ビット固定で各O(n+1)時間・領域。選べる重みの総和がint64_tの上限を超える場合はoverflow_error。
// ScheduleQuery{left,right}: 照会する半開区間。端点はint64_t、left<=right。
// StaticIntervalScheduling(intervals={}): 重みを無視してn<=INT_MAX個の区間を索引化。固定幅でO(n+1)時間・領域。
// size(), empty(), max_count(): 入力数、空判定、全体の最大個数。各O(1)時間。
// max_count(left,right): [left,right)に収まる区間の最大個数。固定長整数でO(1)時間。
// max_counts(queries): q件のScheduleQuery{left,right}に入力順で答える。O(q+1)時間、O(q+1)追加領域。
// schedule(), schedule(left,right): 最大個数kを達成する元の添字を時刻順に返す。O(k+1)時間。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_INTERVAL_SCHEDULING_DEFINED
#define SIRKIT_INTERVAL_SCHEDULING_DEFINED

struct ScheduleInterval
{
    std::int64_t left;
    std::int64_t right;
    std::int64_t weight = 1;
};

struct WeightedIntervalSchedule
{
    std::int64_t weight;
    std::vector<std::size_t> indices;
};

namespace detail
{
inline constexpr std::size_t kScheduleRadixThreshold = 2048;

inline int schedule_index_size(std::size_t n)
{
    if (n > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("StaticIntervalScheduling: too many intervals");
    }
    return static_cast<int>(n);
}

// 最小値との差を下位桁から安定に整列する。符号をまたぐ差も符号なしで取る。
template <class Id, class Key>
inline std::vector<Id> schedule_time_order(std::size_t n, Key key)
{
    std::vector<Id> order(n);
    std::iota(order.begin(), order.end(), Id{0});
    if (std::ranges::is_sorted(order, {}, key))
    {
        return order;
    }
    if (n < kScheduleRadixThreshold)
    {
        std::ranges::sort(order, {}, key);
        return order;
    }
    auto low = key(0);
    bool descending = true;
    for (std::size_t i = 1; i < n; ++i)
    {
        low = std::min(low, key(i));
        descending &= key(i) <= key(i - 1);
    }
    if (descending)
    {
        std::ranges::reverse(order);
        return order;
    }
    const auto base = static_cast<std::uint64_t>(low);
    std::uint64_t varying = 0;
    std::array<std::array<Id, 256>, 8> hist{};
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto x = static_cast<std::uint64_t>(key(i)) - base;
        varying |= x;
        for (int j = 0; j < 8; ++j)
        {
            ++hist[j][(x >> (8 * j)) & 255U];
        }
    }
    std::vector<Id> tmp(n);
    for (int j = 0; varying != 0; ++j, varying >>= 8)
    {
        if ((varying & 255U) == 0)
        {
            continue;
        }
        auto &pos = hist[j];
        Id sum = 0;
        for (auto &x : pos)
        {
            const auto count = x;
            x = sum;
            sum += count;
        }
        for (const auto i : order)
        {
            const auto x = static_cast<std::uint64_t>(key(i)) - base;
            tmp[pos[(x >> (8 * j)) & 255U]++] = i;
        }
        tmp.swap(order);
    }
    return order;
}

inline void check_schedule_interval([[maybe_unused]] const ScheduleInterval &interval)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (interval.left >= interval.right)
    {
        throw std::invalid_argument("interval_scheduling: empty or reversed interval");
    }
#endif
}

// 共通部分があると全体で高々1件しか選べない。交わらない2件を見つけたら打ち切る。
inline std::optional<ScheduleInterval> schedule_intersection(std::span<const ScheduleInterval> intervals)
{
    if (intervals.empty())
    {
        return std::nullopt;
    }
    auto left = std::numeric_limits<std::int64_t>::min();
    auto right = std::numeric_limits<std::int64_t>::max();
    for (const auto &job : intervals)
    {
        left = std::max(left, job.left);
        right = std::min(right, job.right);
        if (left >= right)
        {
            return std::nullopt;
        }
    }
    return ScheduleInterval{left, right};
}
} // namespace detail

inline std::vector<std::size_t> interval_schedule_max_count(std::span<const ScheduleInterval> intervals)
{
    if (detail::schedule_intersection(intervals))
    {
        return {0};
    }
    auto order = detail::schedule_time_order<std::size_t>(
        intervals.size(), [&](auto i) { return intervals[i].right; });
    std::size_t count = 0;
    auto last = std::numeric_limits<std::int64_t>::min();
    for (const auto id : order)
    {
        const auto &interval = intervals[id];
        detail::check_schedule_interval(interval);
        if (last <= interval.left)
        {
            last = interval.right;
            order[count++] = id;
        }
    }
    order.resize(count);
    if (count < intervals.size() / 4)
    {
        return {order.begin(), order.end()};
    }
    return order;
}

// 開始順なら、それまでに終わる仕事の個数は減らず、自分自身の終了時刻が走査の番兵になる。
// 小さい入力では二分探索で同じ個数を求める。復元には終了順の添字列を末尾から再利用する。
inline WeightedIntervalSchedule interval_schedule_max_weight(std::span<const ScheduleInterval> intervals)
{
    if (detail::schedule_intersection(intervals))
    {
        const auto best = std::ranges::max_element(intervals, {}, &ScheduleInterval::weight);
        const auto id = static_cast<std::size_t>(best - intervals.begin());
        const auto w = best->weight;
        return w > 0 ? WeightedIntervalSchedule{w, {id}} : WeightedIntervalSchedule{};
    }
    auto order = detail::schedule_time_order<std::size_t>(
        intervals.size(), [&](auto i) { return intervals[i].right; });
    std::vector<std::size_t> previous(order.size());
    if (order.size() >= detail::kScheduleRadixThreshold)
    {
        const auto start = [&](auto i) { return intervals[i].left; };
        std::vector<std::size_t> starts;
        if (!std::ranges::is_sorted(order, {}, start))
        {
            starts = detail::schedule_time_order<std::size_t>(intervals.size(), start);
        }
        std::size_t end = 0;
        for (const auto id : starts.empty() ? order : starts)
        {
            const auto &job = intervals[id];
            detail::check_schedule_interval(job);
            while (intervals[order[end]].right <= job.left)
            {
                ++end;
            }
            previous[id] = end;
        }
    }
    std::vector<std::int64_t> best(order.size() + 1);
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        const auto &interval = intervals[order[i]];
        auto &prefix = previous[order[i]];
        if (order.size() < detail::kScheduleRadixThreshold)
        {
            detail::check_schedule_interval(interval);
            constexpr std::size_t kTail = 8; // 直前の数件で間に合うときは末尾だけを走査する。
            if (i < kTail || intervals[order[i - kTail]].right <= interval.left)
            {
                prefix = i;
                while (prefix != 0 && intervals[order[prefix - 1]].right > interval.left)
                {
                    --prefix;
                }
            }
            else
            {
                const auto it = std::upper_bound(
                    order.begin(), order.begin() + static_cast<std::ptrdiff_t>(i - kTail), interval.left,
                    [&](std::int64_t t, std::size_t j) { return t < intervals[j].right; });
                prefix = static_cast<std::size_t>(it - order.begin());
            }
        }
        if (interval.weight > std::numeric_limits<std::int64_t>::max() - best[prefix])
        {
            throw std::overflow_error("interval_schedule_max_weight: selected weight overflows");
        }
        best[i + 1] = std::max(best[i], best[prefix] + interval.weight);
    }
    std::size_t begin = order.size();
    for (auto end = order.size(); end != 0;)
    {
        const auto i = end - 1;
        if (best[end] == best[i])
        {
            end = i;
        }
        else
        {
            const auto id = order[i];
            order[--begin] = id;
            end = previous[id];
        }
    }
    if (begin == 0)
    {
        return {best.back(), std::move(order)};
    }
    return {best.back(), {order.begin() + static_cast<std::ptrdiff_t>(begin), order.end()}};
}

struct ScheduleQuery
{
    std::int64_t left;
    std::int64_t right;
};

class StaticIntervalScheduling
{
    using Time = std::int64_t;
    struct Link
    {
        int id;
        int next;
        int depth;
        int preorder;
    };

    // 時刻の上位ビットごとに先頭の順位を記録。密集した部分だけ次の桁で再分割する。
    struct Directory
    {
        static constexpr int kFringe = 16;
        static constexpr int kLeafSize = 128;

        int first = 0, last = 0, shift = 0, trim = 0;
        std::vector<int> offset;
        std::vector<Directory> children;

        // 少数の外れ値を除き、中央の分布に合わせて表を作る。
        // 負の要素には子の番号を符号化する。元の開始順位は子の first にある。
        void build(const std::vector<Time> &keys, int lo, int hi)
        {
            first = lo;
            last = hi;
            const int n = hi - lo;
            if (n == 0)
            {
                return;
            }
            auto base = static_cast<std::uint64_t>(keys[lo]);
            auto width = static_cast<std::uint64_t>(keys[hi - 1]) - base;
            if (width == static_cast<std::uint64_t>(n - 1))
            {
                return; // 連続した整数なら時刻の差が順位の差になる。
            }
            if (n >= 4 * kFringe)
            {
                const auto inner = static_cast<std::uint64_t>(keys[hi - 1 - kFringe]) -
                                   static_cast<std::uint64_t>(keys[lo + kFringe]);
                if (inner <= width / 4)
                {
                    trim = kFringe;
                    lo += trim;
                    hi -= trim;
                    base = static_cast<std::uint64_t>(keys[lo]);
                    width = inner;
                    if (width == static_cast<std::uint64_t>(hi - lo - 1))
                    {
                        return;
                    }
                }
            }
            const int bits = std::bit_width(width);
            const int index_bits = std::bit_width(static_cast<unsigned>(n));
            shift = std::max(0, bits - index_bits);
            const auto bins = static_cast<std::size_t>(width >> shift) + 1;
            offset.resize(bins + 1);
            offset[0] = lo;
            for (int i = lo; i < hi; ++i)
            {
                ++offset[((static_cast<std::uint64_t>(keys[i]) - base) >> shift) + 1];
            }
            for (std::size_t b = 0; b < bins; ++b)
            {
                const int amount = offset[b + 1];
                offset[b + 1] += offset[b];
                if (amount > kLeafSize)
                {
                    children.emplace_back().build(keys, offset[b], offset[b + 1]);
                    offset[b] = -static_cast<int>(children.size());
                }
            }
        }

        template <bool Upper>
        int rank(const std::vector<Time> &keys, Time t) const
        {
            const auto before = [t](Time x) { return Upper ? x <= t : x < t; };
            const int a = first + trim;
            const int end = last - trim;
            if (first == last || t < keys[a])
            {
                const auto it = std::partition_point(keys.begin() + first, keys.begin() + a, before);
                return static_cast<int>(it - keys.begin());
            }
            if (t > keys[end - 1])
            {
                const auto it = std::partition_point(keys.begin() + end, keys.begin() + last, before);
                return static_cast<int>(it - keys.begin());
            }
            const auto x = static_cast<std::uint64_t>(t) - static_cast<std::uint64_t>(keys[a]);
            if (offset.empty())
            {
                return a + static_cast<int>(x) + Upper;
            }
            const auto b = static_cast<std::size_t>(x >> shift);
            if (shift == 0)
            {
                return offset[b + Upper];
            }
            const int lo = offset[b];
            if (lo < 0)
            {
                return children[-lo - 1].rank<Upper>(keys, t);
            }
            const int next = offset[b + 1];
            const int hi = next < 0 ? children[-next - 1].first : next;
            int k = lo; // 最後の区画は必ず空でないため、空の区画でも keys[lo] を読める。
            for (int n = hi - lo; n > 1; n -= n / 2)
            {
                const int mid = k + n / 2;
                k = before(keys[mid]) ? mid : k;
            }
            return std::min(hi, k + before(keys[k]));
        }
    };

    Directory left_, right_;
    int size_ = 0;
    std::vector<Time> starts_, ends_;
    std::vector<Link> links_;

    static void check_window([[maybe_unused]] Time left, [[maybe_unused]] Time right)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right)
        {
            throw std::invalid_argument("StaticIntervalScheduling: reversed window");
        }
#endif
    }

    // 他の仕事を含む区間を除く。共通部分が仕事そのものなら1件だけ残る。
    void build(std::span<const ScheduleInterval> intervals)
    {
        if (const auto common = detail::schedule_intersection(intervals))
        {
            for (int i = 0; i < size_; ++i)
            {
                const auto &job = intervals[i];
                if (job.left == common->left && job.right == common->right)
                {
                    starts_.push_back(job.left);
                    ends_.push_back(job.right);
                    links_.push_back({i, 0, 0, 0});
                    return;
                }
            }
        }
        const auto order = detail::schedule_time_order<int>(
            intervals.size(), [&](auto i) { return intervals[i].left; });
        starts_.reserve(intervals.size());
        ends_.reserve(intervals.size());
        links_.reserve(intervals.size() + 1);
        for (const auto id : order)
        {
            const auto &job = intervals[id];
            detail::check_schedule_interval(job);
            if (!starts_.empty() && starts_.back() == job.left && ends_.back() <= job.right)
            {
                continue;
            }
            while (!ends_.empty() && ends_.back() >= job.right)
            {
                starts_.pop_back();
                ends_.pop_back();
                links_.pop_back();
            }
            starts_.push_back(job.left);
            ends_.push_back(job.right);
            links_.push_back({id, 0, 0, 0});
        }
    }

    // 昇順に部分木の大きさと親からの相対位置を、降順に深さと行きがけ順を求める。
    void label()
    {
        const int n = static_cast<int>(links_.size());
        links_.push_back({-1, n, 0, 0}); // 全体の根。次の仕事がなければここで止まる。
        if (n < size_ / 4)
        {
            starts_.shrink_to_fit();
            ends_.shrink_to_fit();
            links_.shrink_to_fit();
        }
        std::vector<int> descendants(links_.size());
        int next = 0;
        for (int i = 0; i < n; ++i)
        {
            while (next < n && starts_[next] < ends_[i])
            {
                ++next;
            }
            links_[i].next = next;
            links_[i].preorder = descendants[next] + 1;
            descendants[next] += descendants[i] + 1;
        }
        for (int i = n; i-- > 0;)
        {
            auto &v = links_[i];
            const auto &parent = links_[v.next];
            v.depth = parent.depth + 1;
            v.preorder += parent.preorder;
        }
    }

    // [first, stop) の仕事だけが候補。同じ深さでは添字順と行きがけ順が一致する。
    int count(int first, int stop) const
    {
        if (first >= stop)
        {
            return 0;
        }
        const auto &a = links_[first];
        const auto &b = links_[stop];
        return a.depth - b.depth + static_cast<int>(a.preorder < b.preorder);
    }

    void swap(StaticIntervalScheduling &other) noexcept
    {
        std::swap(size_, other.size_);
        starts_.swap(other.starts_);
        ends_.swap(other.ends_);
        links_.swap(other.links_);
        std::swap(left_, other.left_);
        std::swap(right_, other.right_);
    }

public:
    explicit StaticIntervalScheduling(std::span<const ScheduleInterval> intervals = {})
        : size_(detail::schedule_index_size(intervals.size()))
    {
        build(intervals);
        label();
        left_.build(starts_, 0, static_cast<int>(starts_.size()));
        right_.build(ends_, 0, static_cast<int>(ends_.size()));
    }

    StaticIntervalScheduling(const StaticIntervalScheduling &) = default;

    StaticIntervalScheduling(StaticIntervalScheduling &&other) noexcept
    {
        swap(other);
    }

    StaticIntervalScheduling &operator=(StaticIntervalScheduling other) noexcept
    {
        swap(other);
        return *this;
    }

    int size() const noexcept
    {
        return size_;
    }

    bool empty() const noexcept
    {
        return size_ == 0;
    }

    int max_count() const noexcept
    {
        return empty() ? 0 : links_.front().depth;
    }

    int max_count(Time left, Time right) const
    {
        check_window(left, right);
        const int stop = right_.rank<true>(ends_, right);
        return count(left_.rank<false>(starts_, left), stop);
    }

    std::vector<int> max_counts(std::span<const ScheduleQuery> queries) const
    {
        std::vector<int> result(queries.size());
        for (std::size_t i = 0; i < queries.size(); ++i)
        {
            result[i] = max_count(queries[i].left, queries[i].right);
        }
        return result;
    }

    std::vector<int> schedule(Time left, Time right) const
    {
        check_window(left, right);
        std::vector<int> result;
        const int first = left_.rank<false>(starts_, left);
        const int stop = right_.rank<true>(ends_, right);
        result.reserve(count(first, stop));
        for (int i = first; i < stop; i = links_[i].next)
        {
            result.push_back(links_[i].id);
        }
        return result;
    }

    std::vector<int> schedule() const
    {
        return schedule(std::numeric_limits<Time>::min(), std::numeric_limits<Time>::max());
    }
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
