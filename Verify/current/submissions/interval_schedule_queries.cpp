#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 7de3a9e660a101a72e61948b26e05d8b563d52ccdb61abf471a90f8ebbd3cc34
// Verify: https://atcoder.jp/contests/utpc2012/tasks/utpc2012_08
// Submission: https://atcoder.jp/contests/utpc2012/submissions/81714627

// Library: Algorithm/Interval_Scheduling.cpp
// SPDX-License-Identifier: CC0-1.0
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

#include <cstddef>
#include <vector>

int main()
{
    std::size_t n = 0, q = 0;
    verify_in >> n >> q;
    std::vector<sirkit::ScheduleInterval> jobs(n);
    std::vector<sirkit::ScheduleQuery> queries(q);
    for (auto &job : jobs)
    {
        verify_in >> job.left >> job.right;
    }
    for (auto &query : queries)
    {
        verify_in >> query.left >> query.right;
    }
    const sirkit::StaticIntervalScheduling index(jobs);
    for (const int answer : index.max_counts(queries))
    {
        verify_out << answer << '\n';
    }
}
