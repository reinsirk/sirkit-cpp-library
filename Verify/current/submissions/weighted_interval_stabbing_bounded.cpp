#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 6cd490cb44c0edea540f110c08ab5517f8a366610ea7ad62d07ca0e4c41ceb42
// Verify: https://atcoder.jp/contests/awc0192/tasks/awc0192_e
// Submission: https://atcoder.jp/contests/awc0192/submissions/81257206

// Library: Algorithm/Weighted_Interval_Stabbing.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（重み付き区間の得点）: https://atcoder.jp/contests/dp/tasks/dp_w
// 参考（点数制約付きの凹性）: https://arxiv.org/abs/2611.34089
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/weighted_interval_stabbing.md
//
// API一覧
// StabbingInterval{left,right,weight}: 0始まりの半開区間[left,right)とint64_tの重み。負の重み・重複・空区間可。
// maximize_interval_stabbing_weight(n,intervals): 区間に選択点が1個以上あれば、その重みを1回得る。合計を最大にする。
// IntervalStabbingResult{weight,points}: 最大合計と、それを達成する0始まりの選択点の昇順列。選択なしも可。
// 0<=n<INT_MAX、0<=left<=right<=n。途中の得点と遅延加算値はint64_tに収まること。
// 区間数mとし、O(1+(n+m)*log(n+2))時間・O(n+m+1)領域。
// maximize_bounded_interval_stabbing_weight(n,intervals,max_points): 高々max_points点での最大値と点列。max_points>=0、重みは非負。
// 空区間を除く重みの総和WはINT64_MAX以下。正の重みを持つ非空区間の異なる右端数をdとする。
// O(1+m*log(m+1)+(m+d)*log(d+2)*log(W+2))時間・O(m+d+1)領域。nに比例する領域を使わない。
//
// [同梱の遅延セグメント木]
// [LazySegmentTree<S,op,e,F,mapping,composition,id>]
// LazySegmentTree()/LazySegmentTree(int n)/LazySegmentTree(vector<S>): 空列/e()のn要素/列から構築。O(n+1)時間・領域。
// op(S,S)は結合的でe()が左右の単位元。mapping(F,S)は作用、composition(newer,older)はolderの後にnewerを適用し、id()は恒等作用。
// mapping(F,S,size_t length)も拡張として使用可。両方呼べる場合は2引数を使う。演算・コピーはO(1)とする。
// 添字・区間端・nはint、0<=n<=INT_MAXで、内部容量にも収まること。区間は0始まりの半開。size()/empty(): 要素数/空か、O(1)。
// 点添字は0<=p<size()、区間は0<=l<=r<=size()。
// set(int p,S x)/apply(int p,F f)/apply(int l,int r,F f): 点代入/点作用/区間作用。get(int p)/prod(int l,int r): 点の値/左からの区間積。O(log(n+1))。
// all_prod(): 全積のS値、O(1)。空区間・空列の積はe()。照会でも遅延伝播で内部状態を変更する。
// max_right<pred>(int l)/min_left<pred>(int r): 関数bool pred(S)で境界探索。max_right(l,pred)/min_left(r,pred): 関数オブジェクト版。戻り値int、O(log(n+1))。
// pred(e())==true、同じ値に同じ結果を返し、区間を延ばすと真から偽へ一度だけ変わること。単調性のために全要素を走査しない。
// values(): 全点を伝播して列を返す。O(n+1)。assign(vector<S>)/reset(int n)/reset(): 列を再構築/n要素/現在の長さを単位元へ戻す。O(旧n+n+1)。
// clear()/swap(other): 空へ戻す/交換。O(旧n+1)/O(1)。コピーは独立、移動元は空。演算等が例外を投げる場合は内容の強い保証なし。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>
#include <iterator>
#include <numeric>
#include <optional>
#include <span>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SEGMENT_ARRAY_CAPACITY_DEFINED
#define SIRKIT_SEGMENT_ARRAY_CAPACITY_DEFINED
namespace detail {
inline std::size_t CheckedSegmentLeafBase(std::size_t count, std::size_t limit, const char* error) {
    if (count == 0) return 1;
    if (count > std::bit_floor(limit)) throw std::length_error(error);
    return std::bit_ceil(count);
}

inline int CheckedSegmentArrayCount(std::size_t count, const char* error) {
    if (count > static_cast<std::size_t>(std::numeric_limits<int>::max())) throw std::length_error(error);
    return static_cast<int>(count);
}
}
#endif

#ifndef SIRKIT_LAZY_SEGMENT_TREE_DEFINED
#define SIRKIT_LAZY_SEGMENT_TREE_DEFINED
template<class S, auto op, auto e, class F, auto mapping, auto composition, auto id>
class LazySegmentTree {
    static_assert(std::is_invocable_r_v<S, decltype(op), const S&, const S&>);
    static_assert(std::is_invocable_r_v<S, decltype(e)>);
    static_assert(std::is_invocable_r_v<S, decltype(mapping), const F&, const S&>
        || std::is_invocable_r_v<S, decltype(mapping), const F&, const S&, std::size_t>);
    static_assert(std::is_invocable_r_v<F, decltype(composition), const F&, const F&>);
    static_assert(std::is_invocable_r_v<F, decltype(id)>);
    S value_identity_;
    F update_identity_;
    std::size_t n_ = 0, base_ = 1, height_ = 0;
    std::vector<S> data_;
    std::vector<F> lazy_;
    std::vector<std::uint8_t> pending_;
    static std::size_t leaf_base(std::size_t n) {
        const auto limit = std::min({std::vector<S>{}.max_size() / 2,
                                     std::vector<F>{}.max_size(), std::vector<std::uint8_t>{}.max_size()});
        return detail::CheckedSegmentLeafBase(n, limit, "LazySegmentTree: size");
    }
    static std::size_t checked_size(int n) {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 0) throw std::invalid_argument("LazySegmentTree: size");
#endif
        return static_cast<std::size_t>(n);
    }
    static int vector_size(const std::vector<S>& values) {
        return detail::CheckedSegmentArrayCount(values.size(), "LazySegmentTree: size");
    }
    void check_index(int i) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (i < 0 || static_cast<std::size_t>(i) >= n_) throw std::out_of_range("LazySegmentTree: index");
#else
        (void)i;
#endif
    }
    void check_range(int l, int r) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (l < 0 || l > r || static_cast<std::size_t>(r) > n_) throw std::out_of_range("LazySegmentTree: range");
#else
        (void)l; (void)r;
#endif
    }
    static std::size_t aligned_node(std::size_t value) {
        if (value == 0) std::unreachable();
        return value >> std::countr_zero(value);
    }
    void pull(std::size_t p) { data_[p] = std::invoke(op, data_[2 * p], data_[2 * p + 1]); }
    void act(std::size_t p, const F& f, std::size_t length) {
        if constexpr (std::is_invocable_r_v<S, decltype(mapping), const F&, const S&>)
            data_[p] = std::invoke(mapping, f, data_[p]);
        else data_[p] = std::invoke(mapping, f, data_[p], length);
        if (p < base_) {
            if (pending_[p]) lazy_[p] = std::invoke(composition, f, lazy_[p]);
            else { lazy_[p] = f; pending_[p] = 1; }
        }
    }
    void push(std::size_t p, std::size_t length) {
        if (!pending_[p]) return;
        act(2 * p, lazy_[p], length / 2);
        act(2 * p + 1, lazy_[p], length / 2);
        pending_[p] = 0;
    }
    void push_path(std::size_t leaf) {
        for (auto level = height_; level; --level) push(leaf >> level, std::size_t{1} << level);
    }
    void push_boundary(std::size_t l, std::size_t r) {
        for (auto level = height_; level; --level) {
            const auto length = std::size_t{1} << level;
            if (l & (length - 1)) push(l >> level, length);
            if (r & (length - 1)) push((r - 1) >> level, length);
        }
    }
    void pull_path(std::size_t leaf) {
        for (leaf >>= 1; leaf; leaf >>= 1) pull(leaf);
    }
public:
    LazySegmentTree() : LazySegmentTree(0) {}
    explicit LazySegmentTree(int n)
        : value_identity_(std::invoke(e)), update_identity_(std::invoke(id)), n_(checked_size(n)), base_(leaf_base(n_)),
          data_(n_ ? 2 * base_ : 0, value_identity_), lazy_(n_ ? base_ : 0, update_identity_), pending_(n_ ? base_ : 0, 0) {
        for (auto p = base_; p > 1; p >>= 1) ++height_;
    }
    explicit LazySegmentTree(const std::vector<S>& values) : LazySegmentTree(vector_size(values)) {
        if (!n_) return;
        std::copy(values.begin(), values.end(), data_.begin() + base_);
        for (auto p = base_; p > 1;) pull(--p);
    }
    LazySegmentTree(const LazySegmentTree&) = default;
    LazySegmentTree& operator=(const LazySegmentTree& other) {
        if (this != &other) { LazySegmentTree replacement(other); swap(replacement); }
        return *this;
    }
    LazySegmentTree(LazySegmentTree&& other)
        : value_identity_(other.value_identity_), update_identity_(other.update_identity_),
          n_(other.n_), base_(other.base_), height_(other.height_), data_(std::move(other.data_)),
          lazy_(std::move(other.lazy_)), pending_(std::move(other.pending_)) {
        other.clear();
    }
    LazySegmentTree& operator=(LazySegmentTree&& other) {
        if (this != &other) { LazySegmentTree replacement(std::move(other)); swap(replacement); }
        return *this;
    }
    int size() const noexcept { return static_cast<int>(n_); }
    bool empty() const noexcept { return n_ == 0; }
    S get(int i) {
        check_index(i);
        const auto leaf = base_ + i;
        push_path(leaf);
        return data_[leaf];
    }
    void set(int i, S value) {
        check_index(i);
        const auto leaf = base_ + i;
        push_path(leaf); data_[leaf] = value; pull_path(leaf);
    }
    void apply(int i, F f) {
        check_index(i);
        const auto leaf = base_ + i;
        push_path(leaf); act(leaf, f, 1); pull_path(leaf);
    }
    void apply(int l, int r, F f) {
        check_range(l, r);
        if (l == r) return;
        const auto begin = base_ + static_cast<std::size_t>(l);
        const auto end = base_ + static_cast<std::size_t>(r);
        push_boundary(begin, end);
        auto left = begin, right = end;
        std::size_t length = 1;
        while (left < right) {
            if (left & 1) act(left++, f, length);
            if (right & 1) act(--right, f, length);
            left >>= 1; right >>= 1; length *= 2;
        }
        for (std::size_t level = 1; level <= height_; ++level) {
            const auto span = std::size_t{1} << level;
            if (begin & (span - 1)) pull(begin >> level);
            if (end & (span - 1)) pull((end - 1) >> level);
        }
    }
    S prod(int l, int r) {
        check_range(l, r);
        if (l == r) return value_identity_;
        auto begin = base_ + static_cast<std::size_t>(l);
        auto end = base_ + static_cast<std::size_t>(r);
        push_boundary(begin, end);
        // コピー専用型に、局所値を返す際の暗黙ムーブを要求しない。
        if constexpr (!std::is_move_constructible_v<S>) {
            S left = value_identity_, right = value_identity_;
            for (; begin < end; begin >>= 1, end >>= 1) {
                if (begin & 1) left = std::invoke(op, left, data_[begin++]);
                if (end & 1) right = std::invoke(op, data_[--end], right);
            }
            return std::invoke(op, left, right);
        } else {
            auto step = begin & (~begin + 1);
            if (step > end - begin) {
                S result = data_[aligned_node(end) - 1];
                end -= end & (~end + 1);
                while (begin < end) {
                    result = std::invoke(op, data_[aligned_node(end) - 1], result);
                    end -= end & (~end + 1);
                }
                return result;
            }
            S left = data_[aligned_node(begin)];
            begin += step;
            while (begin < end && (step = begin & (~begin + 1)) <= end - begin) {
                left = std::invoke(op, left, data_[aligned_node(begin)]);
                begin += step;
            }
            if (begin == end) return left;
            S right = data_[aligned_node(end) - 1];
            end -= end & (~end + 1);
            while (begin < end) {
                right = std::invoke(op, data_[aligned_node(end) - 1], right);
                end -= end & (~end + 1);
            }
            return std::invoke(op, left, right);
        }
    }

    S all_prod() { return n_ ? data_[1] : value_identity_; }
    template<bool (*pred)(S)> int max_right(int l) {
        return max_right(l, pred);
    }
    template<class Pred> int max_right(int l, Pred pred) {
        check_range(l, l);
#ifndef SKIP_RUNTIME_CHECKS
        if (!pred(value_identity_)) throw std::invalid_argument("LazySegmentTree: predicate(identity)");
#endif
        if (static_cast<std::size_t>(l) == n_) return size();
        auto node = base_ + l;
        push_path(node);
        std::size_t length = 1;
        S accumulated = value_identity_;
        while (true) {
            while (!(node & 1)) { node >>= 1; length *= 2; }
            S candidate = std::invoke(op, accumulated, data_[node]);
            if (!pred(candidate)) {
                while (node < base_) {
                    push(node, length); node *= 2; length /= 2;
                    S next = std::invoke(op, accumulated, data_[node]);
                    if (pred(next)) { accumulated = std::move(next); ++node; }
                }
                return static_cast<int>(std::min(n_, node - base_));
            }
            accumulated = std::move(candidate);
            ++node;
            if ((node & (node - 1)) == 0) return size();
        }
    }
    template<bool (*pred)(S)> int min_left(int r) {
        return min_left(r, pred);
    }
    template<class Pred> int min_left(int r, Pred pred) {
        check_range(r, r);
#ifndef SKIP_RUNTIME_CHECKS
        if (!pred(value_identity_)) throw std::invalid_argument("LazySegmentTree: predicate(identity)");
#endif
        if (r == 0) return 0;
        auto node = base_ + r;
        push_path(node - 1);
        std::size_t length = 1;
        S accumulated = value_identity_;
        while (true) {
            --node;
            while (node > 1 && (node & 1)) { node >>= 1; length *= 2; }
            S candidate = std::invoke(op, data_[node], accumulated);
            if (!pred(candidate)) {
                while (node < base_) {
                    push(node, length); node = 2 * node + 1; length /= 2;
                    S next = std::invoke(op, data_[node], accumulated);
                    if (pred(next)) { accumulated = std::move(next); --node; }
                }
                return static_cast<int>(node + 1 - base_);
            }
            accumulated = std::move(candidate);
            if ((node & (node - 1)) == 0) return 0;
        }
    }
    std::vector<S> values() {
        if (!n_) return {};
        for (std::size_t begin = 1, length = base_; begin < base_; begin *= 2, length /= 2)
            for (auto p = begin; p < 2 * begin; ++p) push(p, length);
        return std::vector<S>(data_.begin() + base_, data_.begin() + base_ + n_);
    }
    void assign(const std::vector<S>& values) {
        LazySegmentTree replacement(values); swap(replacement);
    }
    void reset(int n) {
        LazySegmentTree replacement(n); swap(replacement);
    }
    void reset() {
        std::fill(data_.begin(), data_.end(), value_identity_);
        std::fill(lazy_.begin(), lazy_.end(), update_identity_);
        std::fill(pending_.begin(), pending_.end(), 0);
    }
    void clear() noexcept {
        data_.clear(); lazy_.clear(); pending_.clear(); n_ = 0; base_ = 1; height_ = 0;
    }
    void swap(LazySegmentTree& other) noexcept(std::is_nothrow_swappable_v<S> && std::is_nothrow_swappable_v<F>) {
        using std::swap;
        swap(value_identity_, other.value_identity_); swap(update_identity_, other.update_identity_);
        swap(n_, other.n_); swap(base_, other.base_); swap(height_, other.height_);
        data_.swap(other.data_); lazy_.swap(other.lazy_); pending_.swap(other.pending_);
    }
};
#endif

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

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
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
    /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckStabbingSize(point_count);
    const int states = point_count + 1;
    const /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::StabbingEvents events(point_count, intervals);
    LazySegmentTree</*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::StabbingState,
                 /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::BestStabbingState, /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::EmptyStabbingState,
                 std::int64_t, /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ApplyStabbingWeight, /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::AddStabbingWeight,
                 /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::EmptyStabbingWeight> tree(states);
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
    return {weight, /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::TraceStabbingPoints(last, previous)};
}

[[nodiscard]] inline IntervalStabbingResult maximize_bounded_interval_stabbing_weight(
    int point_count, std::span<const StabbingInterval> intervals, int max_points)
{
    /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckStabbingSize(point_count);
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
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckStabbingInterval(point_count, interval);
#ifndef SKIP_RUNTIME_CHECKS
        if (interval.weight < 0)
        {
            throw std::invalid_argument("maximize_bounded_interval_stabbing_weight: negative weight");
        }
#endif
        if (interval.left != interval.right && interval.weight != 0)
        {
            total_weight = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::AddStabbingWeight(total_weight, interval.weight);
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
    const /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::StabbingEvents events(static_cast<int>(coordinates.size()), compressed);
    std::vector<int> previous(events.heads.size());
    auto least = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RunPenalizedStabbing<false>(events, 0, previous);
    auto weight = least.score;
    std::vector<int> points;
    if (least.count <= max_points)
    {
        points = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::TraceStabbingPoints(least.last, previous);
    }
    else
    {
        std::int64_t low = 1, high = total_weight;
        while (low < high)
        {
            const auto penalty = std::midpoint(low, high);
            if (/*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RunPenalizedStabbing<false>(events, penalty).count <= max_points)
            {
                high = penalty;
            }
            else
            {
                low = penalty + 1;
            }
        }
        least = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RunPenalizedStabbing<false>(events, low, previous);
        points = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::TraceStabbingPoints(least.last, previous);
        if (least.count < max_points)
        {
            const auto most = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RunPenalizedStabbing<true>(events, low, previous);
            points = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::StabbingPointsWithCount(std::move(points),
                /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::TraceStabbingPoints(most.last, previous), static_cast<std::size_t>(max_points));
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
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    int n{}, limit{};
    verify_in >> n >> limit;
    std::vector<std::pair<std::int64_t, std::int64_t>> coverage(n);
    std::vector<std::int64_t> candidates;
    candidates.reserve(n);
    for (auto &[left, right] : coverage)
    {
        std::int64_t position{}, radius{};
        verify_in >> position >> radius;
        left = position - radius;
        right = position + radius;
        candidates.push_back(right);
    }
    std::ranges::sort(candidates);
    candidates.erase(std::unique(candidates.begin(), candidates.end()), candidates.end());

    std::vector<sirkit::StabbingInterval> intervals;
    intervals.reserve(n);
    for (const auto &[left, right] : coverage)
    {
        const auto begin = std::ranges::lower_bound(candidates, left) - candidates.begin();
        const auto end = std::ranges::upper_bound(candidates, right) - candidates.begin();
        intervals.push_back({static_cast<int>(begin), static_cast<int>(end), 1});
    }
    const auto result = sirkit::maximize_bounded_interval_stabbing_weight(
        static_cast<int>(candidates.size()), intervals, limit);
    verify_out << result.weight << '\n';
}
