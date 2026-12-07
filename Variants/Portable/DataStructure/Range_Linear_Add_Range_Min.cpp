// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Range_Linear_Add_Range_Min.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_linear_add_range_min.md
//
// API一覧
// RangeLinearAddRangeMin(values): int64_tの列。O(n+1)時間・領域、n<=INT_MAX。
// range_add(l,r,b,c): 各i in [l,r)にb*i+cを加える。空区間は何もしない。O(√n+1)。
// range_min(l,r): [l,r)の最小値。空区間はnullopt。O((√n+1)log(n+2))。
// size(): 要素数。O(1)。添字は0始まり。
// 各操作後の要素はint64_tに収まること。中間の積や累積係数が64ビットを超えても可。
// ブロックの下側凸包と遅延加算を持つ木で探索する。凸包の比較は整数演算で厳密に行う。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_LINEAR_ADD_RANGE_MIN_DEFINED
#define SIRKIT_RANGE_LINEAR_ADD_RANGE_MIN_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline void CheckRangeLinearAddRangeMinSize(std::size_t size)
{
    if (size > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("RangeLinearAddRangeMin: too many values");
    }
}

#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
using RangeLinearAddWide = __int128_t;
#else
// The wide tree needs addition, comparison, and multiplication by an
// index or a distance. Two limbs implement these without compiler extensions.
class RangeLinearAddWide
{
    using Word = std::uint64_t;
    Word high_, low_;

    constexpr RangeLinearAddWide(Word high, Word low) noexcept : high_(high), low_(low) {}

public:
    constexpr RangeLinearAddWide(std::int64_t value = 0) noexcept
        : high_(Word{0} - static_cast<Word>(value < 0)), low_(static_cast<Word>(value)) {}

    [[nodiscard]] explicit constexpr operator std::int64_t() const noexcept
    {
        return std::bit_cast<std::int64_t>(low_);
    }

    [[nodiscard]] explicit constexpr operator Word() const noexcept { return low_; }

    [[nodiscard]] constexpr auto operator<=>(const RangeLinearAddWide &other) const noexcept
    {
        if (const auto order = std::bit_cast<std::int64_t>(high_) <=> std::bit_cast<std::int64_t>(other.high_);
            order != 0)
        {
            return order;
        }
        return low_ <=> other.low_;
    }

    [[nodiscard]] constexpr bool operator==(const RangeLinearAddWide &) const noexcept = default;

    constexpr RangeLinearAddWide &operator+=(RangeLinearAddWide other) noexcept
    {
        const auto low = low_ + other.low_;
        high_ += other.high_ + static_cast<Word>(low < low_);
        low_ = low;
        return *this;
    }

    friend constexpr RangeLinearAddWide operator+(RangeLinearAddWide left, RangeLinearAddWide right) noexcept
    {
        return left += right;
    }

    [[nodiscard]] constexpr RangeLinearAddWide operator-() const noexcept
    {
        return {~high_ + static_cast<Word>(low_ == 0), Word{0} - low_};
    }

    friend constexpr RangeLinearAddWide operator-(RangeLinearAddWide left, RangeLinearAddWide right) noexcept
    {
        return left += -right;
    }

    friend constexpr RangeLinearAddWide operator*(RangeLinearAddWide value, int nonnegative) noexcept
    {
        const auto factor = static_cast<Word>(nonnegative);
        const auto lower = static_cast<std::uint32_t>(value.low_) * factor;
        const auto upper = (value.low_ >> 32) * factor;
        const auto low = lower + (upper << 32);
        return {value.high_ * factor + (upper >> 32) + static_cast<Word>(low < lower), low};
    }
};
#endif
} // namespace detail

class RangeLinearAddRangeMin
{
    using Wide = detail::RangeLinearAddWide;
    using Value = std::int64_t;
    static constexpr Value kInf = std::numeric_limits<Value>::max();

    template <class Number>
    struct Affine
    {
        Number b = 0, c = 0;
        [[nodiscard]] Number at(int x) const noexcept { return b * x + c; }
        Affine &operator+=(Affine other) noexcept
        {
            b += other.b;
            c += other.c;
            return *this;
        }
    };

    template <class Number>
    struct Node
    {
        // Lower bound before this node's own pending update.
        Value lower = 0;
        Affine<Number> pending;
    };

    std::vector<Value> values_;
    std::vector<Node<Value>> narrow_;
    std::vector<Node<Wide>> wide_;
    std::vector<int> hull_;
    std::vector<int> hull_sizes_;
    int block_size_ = 1;
    int base_ = 0;
    Wide absolute_bound_ = 0;
    // Limits all combinations of pending tags and hull cross products in
    // the narrow tree to signed 64-bit arithmetic.
    static constexpr Value kNarrowBound = Value{1} << 46;

    template <bool Narrow>
    auto &nodes() noexcept
    {
        if constexpr (Narrow)
        {
            return narrow_;
        }
        else
        {
            return wide_;
        }
    }
    template <bool Narrow>
    const auto &nodes() const noexcept
    {
        if constexpr (Narrow)
        {
            return narrow_;
        }
        else
        {
            return wide_;
        }
    }

    void widen()
    {
        wide_.resize(narrow_.size());
        for (std::size_t i = 0; i < narrow_.size(); ++i)
        {
            const auto &node = narrow_[i];
            wide_[i] = {node.lower, {node.pending.b, node.pending.c}};
        }
        std::vector<Node<Value>>().swap(narrow_);
    }

    static Wide abs_wide(Value v) noexcept
    {
        return v < 0 ? -Wide{v} : Wide{v};
    }

    template <bool Narrow>
    using Number = std::conditional_t<Narrow, Value, Wide>;

    template <class N>
    void add_values(int first, int last, Affine<N> line)
    {
        using Word = std::uint64_t;
        const auto step = static_cast<Word>(line.b);
        auto delta = static_cast<Word>(line.at(first));
        for (auto i = first; i < last; ++i, delta += step)
        {
            values_[i] = std::bit_cast<Value>(static_cast<Word>(values_[i]) + delta);
        }
    }

    [[nodiscard]] int border(int block) const noexcept
    {
        return static_cast<int>(std::min<std::int64_t>(size(), std::int64_t{block} * block_size_));
    }

    template <bool Narrow>
    [[nodiscard]] static Number<Narrow> lower_bound(const Node<Number<Narrow>> &node, int first, int last,
                                                     Affine<Number<Narrow>> extra) noexcept
    {
        extra += node.pending;
        return node.lower + extra.at(extra.b < 0 ? last : first);
    }

    template <bool Narrow>
    void rebuild(int node_index, int block)
    {
        const auto first = border(block), end = border(block + 1);
        auto *hull = hull_.data() + first;
        hull[0] = first;
        int count = 1;
        auto minimum = values_[first];
        for (int i = first + 1; i < end; ++i)
        {
            const auto value = values_[i];
            minimum = std::min(minimum, value);
            while (count > 1)
            {
                const auto a = hull[count - 2], b = hull[count - 1];
                if ((Number<Narrow>{values_[b]} - values_[a]) * (i - b) <
                    (Number<Narrow>{value} - values_[b]) * (b - a))
                {
                    break;
                }
                --count;
            }
            hull[count++] = i;
        }
        hull_sizes_[block] = count;
        nodes<Narrow>()[node_index] = {minimum, {}};
    }

    template <bool Narrow>
    void pull(int node, int begin, int middle, int end)
    {
        const auto first = border(begin), mid = border(middle), last = border(end);
        const auto left = lower_bound<Narrow>(nodes<Narrow>()[2 * node], first, mid - 1, {});
        const auto right = mid == last ? kInf : lower_bound<Narrow>(nodes<Narrow>()[2 * node + 1], mid, last - 1, {});
        const auto minimum = std::min(left, right);
        if constexpr (Narrow)
        {
            nodes<Narrow>()[node].lower = minimum;
        }
        else
        {
            nodes<Narrow>()[node].lower = static_cast<Value>(std::max<Wide>(minimum, std::numeric_limits<Value>::min()));
        }
    }

    template <bool Narrow>
    void build(int node, int begin, int end)
    {
        if (border(begin) == border(end))
        {
            nodes<Narrow>()[node].lower = kInf;
            return;
        }
        if (end - begin == 1)
        {
            rebuild<Narrow>(node, begin);
            return;
        }
        const auto middle = begin + (end - begin) / 2;
        build<Narrow>(node * 2, begin, middle);
        build<Narrow>(node * 2 + 1, middle, end);
        pull<Narrow>(node, begin, middle, end);
    }

    Value initial_slope(int first, int last) const noexcept
    {
        const auto distance = last - first - 1;
        if (distance < block_size_)
        {
            return 0;
        }
        const auto difference = values_[last - 1] - values_[first];
        const auto rounding = distance / 2;
        const auto slope = (difference + (difference < 0 ? -rounding : rounding)) / distance;
        const auto magnitude = abs_wide(slope) * size();
        if (slope == 0 || absolute_bound_ + magnitude * 2 > kNarrowBound)
        {
            return 0;
        }
        const auto reduction_limit = (difference < 0 ? -difference : difference) / 4;
        const auto anchor = values_[first];
        Value lower = 0, upper = 0;
        for (int part = 1; part <= 3; ++part)
        {
            const auto step = static_cast<int>(std::int64_t{distance} * part / 4);
            const auto value = values_[first + step] - anchor - slope * step;
            lower = std::min(lower, value);
            upper = std::max(upper, value);
        }
        if (upper - lower > reduction_limit)
        {
            return 0;
        }
        for (int i = first + 1; i < last; ++i)
        {
            const auto value = values_[i] - anchor - slope * (i - first);
            lower = std::min(lower, value);
            upper = std::max(upper, value);
            if (upper - lower > reduction_limit)
            {
                return 0;
            }
        }
        return slope;
    }

    void build_narrow(int node, int begin, int end, int attempts, Wide &largest_shift)
    {
        const auto first = border(begin), last = border(end);
        if (attempts == 0 || end - begin == 1 || first == last)
        {
            build<true>(node, begin, end);
            return;
        }
        const auto slope = initial_slope(first, last);
        if (slope != 0)
        {
            // A common slope is a lazy update on this interval. Anchoring
            // the hulls in the residual values keeps lower bounds useful
            // when a later update cancels the original trend.
            for (int i = first; i < last; ++i)
            {
                values_[i] -= slope * i;
            }
            build<true>(node, begin, end);
            narrow_[node].pending.b = slope;
            largest_shift = std::max(largest_shift, abs_wide(slope) * size());
            return;
        }
        const auto middle = begin + (end - begin) / 2;
        build_narrow(node * 2, begin, middle, attempts - 1, largest_shift);
        build_narrow(node * 2 + 1, middle, end, attempts - 1, largest_shift);
        pull<true>(node, begin, middle, end);
    }

    template <bool Narrow>
    void add_partial(int node, int block, int left, int right, Affine<Number<Narrow>> line)
    {
        const auto first = border(block), last = border(block + 1);
        const auto from = std::max(first, left), to = std::min(last, right);
        auto previous = nodes<Narrow>()[node].pending;
        add_values(first, from, previous);
        auto adjusted = previous;
        adjusted += line;
        add_values(from, to, adjusted);
        add_values(to, last, previous);
        rebuild<Narrow>(node, block);
    }

    void add_full_wide(int node, int first, int last, Affine<Wide> line) noexcept
    {
        // At a single point only its increment matters. Repeated updates
        // can otherwise grow the slope without changing the point's value.
        if (last - first == 1)
        {
            line = {0, line.at(first)};
        }
        wide_[node].pending += line;
    }

    void add_wide(int node, int begin, int end, int left, int right, Affine<Wide> line)
    {
        const auto first = border(begin), last = border(end);
        auto &pending = wide_[node].pending;
        if (left <= first && last <= right)
        {
            add_full_wide(node, first, last, line);
            return;
        }
        if (end - begin == 1)
        {
            add_partial<false>(node, begin, left, right, line);
            return;
        }
        const auto middle = begin + (end - begin) / 2;
        const auto mid = border(middle);
        // Push first so the rebuilt leaf starts from representable values.
        // A pending affine function is the difference of two valid states
        // at each endpoint. For two or more points that bounds its slope
        // and intercept well within the wide representation.
        if (pending.b != 0 || pending.c != 0)
        {
            add_full_wide(node * 2, first, mid, pending);
            if (mid != last)
            {
                add_full_wide(node * 2 + 1, mid, last, pending);
            }
            pending = {};
        }
        if (left < mid)
        {
            add_wide(node * 2, begin, middle, left, right, line);
        }
        if (mid < right)
        {
            add_wide(node * 2 + 1, middle, end, left, right, line);
        }
        pull<false>(node, begin, middle, end);
    }

    void add_narrow(int from, int to, Affine<Value> line)
    {
        const auto begin = from / block_size_;
        const auto finish = (to - 1) / block_size_;
        auto first = begin;
        auto after = finish + 1;
        if (from != border(begin))
        {
            add_partial<true>(base_ + begin, begin, from, to, line);
            ++first;
        }
        if (to != border(finish + 1) && finish >= first)
        {
            add_partial<true>(base_ + finish, finish, from, to, line);
            --after;
        }
        // Whole blocks use a disjoint segment-tree cover. Narrow tags can
        // remain at ancestors when a boundary leaf is rebuilt.
        auto l = first + base_, r = after + base_;
        while (l < r)
        {
            if ((l & 1) != 0)
            {
                narrow_[l++].pending += line;
            }
            if ((r & 1) != 0)
            {
                narrow_[--r].pending += line;
            }
            l >>= 1;
            r >>= 1;
        }
        auto x = base_ + begin, y = base_ + finish;
        for (int length = 2; x > 1; length *= 2)
        {
            x >>= 1;
            y >>= 1;
            const auto lo = (begin / length) * length;
            if (lo < first || lo + length > after)
            {
                pull<true>(x, lo, lo + length / 2, lo + length);
            }
            if (x != y)
            {
                const auto hi = (finish / length) * length;
                if (hi + length > after)
                {
                    pull<true>(y, hi, hi + length / 2, hi + length);
                }
            }
        }
    }

    template <bool Narrow>
    [[nodiscard]] Value block_min(int block, int node, Affine<Number<Narrow>> extra) const noexcept
    {
        if (extra.b == 0)
        {
            return static_cast<Value>(Number<Narrow>{nodes<Narrow>()[node].lower} + extra.c);
        }
        const auto *hull = hull_.data() + border(block);
        int left = 0, right = hull_sizes_[block] - 1;
        while (left < right)
        {
            const auto middle = left + (right - left) / 2;
            const auto a = hull[middle], b = hull[middle + 1];
            if (Number<Narrow>{values_[a]} - values_[b] <= extra.b * (b - a))
            {
                right = middle;
            }
            else
            {
                left = middle + 1;
            }
        }
        return static_cast<Value>(Number<Narrow>{values_[hull[left]]} + extra.at(hull[left]));
    }

    template <bool Narrow>
    void query(int node, int begin, int end, int left, int right,
               Affine<Number<Narrow>> extra, Value &best) const
    {
        const auto first = border(begin), last = border(end);
        extra += nodes<Narrow>()[node].pending;
        if (Number<Narrow>{best} <= nodes<Narrow>()[node].lower + extra.at(extra.b < 0 ? last - 1 : first))
        {
            return;
        }
        if (end - begin == 1)
        {
            if (left <= first && last <= right)
            {
                best = std::min(best, block_min<Narrow>(begin, node, extra));
            }
            else
            {
                for (int i = std::max(first, left); i < std::min(last, right); ++i)
                {
                    best = std::min(best, static_cast<Value>(Number<Narrow>{values_[i]} + extra.at(i)));
                }
            }
            return;
        }
        const auto middle = begin + (end - begin) / 2;
        const auto mid = border(middle);
        if (right <= mid)
        {
            query<Narrow>(node * 2, begin, middle, left, right, extra, best);
        }
        else if (left >= mid)
        {
            query<Narrow>(node * 2 + 1, middle, end, left, right, extra, best);
        }
        else
        {
            const auto lo = lower_bound<Narrow>(nodes<Narrow>()[2 * node], std::max(first, left), mid - 1, extra);
            const auto hi = lower_bound<Narrow>(nodes<Narrow>()[2 * node + 1], mid, std::min(last, right) - 1, extra);
            if (lo <= hi)
            {
                query<Narrow>(2 * node, begin, middle, left, right, extra, best);
                query<Narrow>(2 * node + 1, middle, end, left, right, extra, best);
            }
            else
            {
                query<Narrow>(2 * node + 1, middle, end, left, right, extra, best);
                query<Narrow>(2 * node, begin, middle, left, right, extra, best);
            }
        }
    }

    void check([[maybe_unused]] int left, [[maybe_unused]] int right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left < 0 || left > right || right > size())
        {
            throw std::out_of_range("RangeLinearAddRangeMin: invalid range");
        }
#endif
    }

public:
    explicit RangeLinearAddRangeMin(std::span<const Value> input = {})
    {
        /*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckRangeLinearAddRangeMinSize(input.size());
        values_.assign(input.begin(), input.end());
        if (!input.empty())
        {
            block_size_ = std::max(1, static_cast<int>(std::sqrt(static_cast<double>(size()))) / 32);
            const auto blocks = (size() - 1) / block_size_ + 1;
            base_ = static_cast<int>(std::bit_ceil(static_cast<unsigned>(blocks)));
            const auto total = 2 * static_cast<std::size_t>(base_);
            hull_.resize(input.size());
            hull_sizes_.resize(blocks);
            for (const auto value : values_)
            {
                absolute_bound_ = std::max(absolute_bound_, abs_wide(value));
            }
            if (absolute_bound_ <= kNarrowBound)
            {
                narrow_.resize(total);
                // Examine a fixed number of upper levels. The factored
                // subtrees are disjoint, so the largest shift suffices.
                constexpr int kInitialLevels = 3;
                Wide largest_shift = 0;
                build_narrow(1, 0, base_, kInitialLevels, largest_shift);
                absolute_bound_ += largest_shift * 2;
            }
            else
            {
                wide_.resize(total);
                build<false>(1, 0, base_);
            }
        }
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(values_.size());
    }

    void range_add(int left, int right, Value b, Value c)
    {
        check(left, right);
        if (left < right)
        {
            if (absolute_bound_ <= kNarrowBound)
            {
                const auto next = absolute_bound_ + abs_wide(b) * size() + abs_wide(c);
                if (next > kNarrowBound)
                {
                    widen();
                }
                absolute_bound_ = next;
            }
            if (absolute_bound_ <= kNarrowBound)
            {
                add_narrow(left, right, {b, c});
            }
            else
            {
                add_wide(1, 0, base_, left, right, {b, c});
            }
        }
    }

    [[nodiscard]] std::optional<Value> range_min(int left, int right) const
    {
        check(left, right);
        if (left == right)
        {
            return std::nullopt;
        }
        Value best = kInf;
        if (absolute_bound_ <= kNarrowBound)
        {
            query<true>(1, 0, base_, left, right, {}, best);
        }
        else
        {
            query<false>(1, 0, base_, left, right, {}, best);
        }
        return best;
    }
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
