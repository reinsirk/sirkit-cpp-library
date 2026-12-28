// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Grouped_Isotonic_Regression.cpp
// 参考（複数の観測値に対するPAVA）: https://atcoder.jp/contests/abc490/editorial/30205
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/grouped_isotonic_regression.md
//
// API一覧
// GroupedIsotonicL1(groups={}): 空でないint64_tの列を組ごとに整列し、繰り返し使えるよう保持する。
// size(), empty(): 登録した組数と空判定。O(1)時間。コピーは独立、移動元は空。
// GroupedIsotonicL1::Term{group,shift=0}: 0始まりの組番号と全観測値に加えるint64_tの定数。同じ組を再利用できる。
// fit(terms): 各項に1つの値を割り当て、非減少の制約下で絶対誤差の総和を最小にする。
//   Result{cost,values}は最小費用uint64_tと各位置で最小の最適解int64_t列。空の照会も可。
// minimum_cost(terms): 最小費用だけを返す。平行移動や費用が範囲を超えるとoverflow_error。
// 通常版は空の組をinvalid_argument、組番号の範囲外をout_of_rangeで拒否。
// 照会の観測数がINT64_MAXを超えるとlength_error。構築時も組単独の費用が範囲を超えるとoverflow_error。
// 登録観測数Nで構築O(1+N log(N+1))時間・O(N+1)領域。照会の項数k、最長の組の長さmとして
//   64ビット固定で照会O(1+k log(m+1))時間・O(k+1)追加領域。少数の項は中央値を使うPAVAで処理。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_GROUPED_ISOTONIC_L1_DEFINED
#define SIRKIT_GROUPED_ISOTONIC_L1_DEFINED

namespace detail
{
inline std::int64_t grouped_isotonic_size(std::int64_t total, std::size_t n)
{
    if (n > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max() - total))
    {
        throw std::length_error("GroupedIsotonicL1: too many observations");
    }
    return total + static_cast<std::int64_t>(n);
}
} // namespace detail

class GroupedIsotonicL1
{
public:
    struct Term
    {
        std::size_t group;
        std::int64_t shift = 0;
    };

    struct Result
    {
        std::uint64_t cost;
        std::vector<std::int64_t> values;
    };

    explicit GroupedIsotonicL1(std::vector<std::vector<std::int64_t>> groups = {})
    {
        groups_.reserve(groups.size());
        for (auto &samples : groups)
        {
            groups_.emplace_back(std::move(samples));
        }
    }

    GroupedIsotonicL1(const GroupedIsotonicL1 &) = default;

    GroupedIsotonicL1(GroupedIsotonicL1 &&other) noexcept
    {
        groups_.swap(other.groups_);
    }

    GroupedIsotonicL1 &operator=(GroupedIsotonicL1 other) noexcept
    {
        groups_.swap(other.groups_);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return groups_.size();
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return groups_.empty();
    }

    [[nodiscard]] Result fit(std::span<const Term> terms) const
    {
        Result result{0, std::vector<std::int64_t>(terms.size())};
        result.cost = solve(terms, result.values);
        return result;
    }

    [[nodiscard]] std::uint64_t minimum_cost(std::span<const Term> terms) const
    {
        return solve(terms, {});
    }

private:
    using Value = std::int64_t;
    using Cost = std::uint64_t;
    static constexpr std::size_t kSmall = 16;

    static Cost add(Cost a, Cost b)
    {
        if (b > std::numeric_limits<Cost>::max() - a)
        {
            throw std::overflow_error("GroupedIsotonicL1: cost overflow");
        }
        return a + b;
    }

    struct Group
    {
        std::vector<Value> x;
        std::vector<Cost> prefix;
        Cost base = 0;

        explicit Group(std::vector<Value> samples) : x(std::move(samples)), prefix(x.size() + 1)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (x.empty())
            {
                throw std::invalid_argument("GroupedIsotonicL1: empty group");
            }
#endif
            if (!std::is_sorted(x.begin(), x.end()))
            {
                std::sort(x.begin(), x.end());
            }
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                prefix[i + 1] = prefix[i] + static_cast<Cost>(x[i]);
            }
            // 両端から対にする。各対は2点の間ならどこでも差が最小費用となる。
            for (std::size_t i = 0; i < x.size() / 2; ++i)
            {
                base = add(base, static_cast<Cost>(x[x.size() - 1 - i]) - static_cast<Cost>(x[i]));
            }
        }

        Value median(Value shift) const
        {
            if ((shift > 0 && x.back() > std::numeric_limits<Value>::max() - shift) ||
                (shift < 0 && x.front() < std::numeric_limits<Value>::min() - shift))
            {
                throw std::overflow_error("GroupedIsotonicL1: shifted sample overflow");
            }
            return x[(x.size() - 1) / 2] + shift;
        }

        Cost loss(Value shift, Value center, Value fitted) const
        {
            if (center == fitted)
            {
                return base;
            }
            const bool right = center < fitted;
            const Cost gap = right ? static_cast<Cost>(fitted) - static_cast<Cost>(center)
                                   : static_cast<Cost>(center) - static_cast<Cost>(fitted);
            const std::size_t half = x.size() / 2;
            const auto middle = x.end() - half;
            const auto less = [shift](Value value, Value query) { return value + shift < query; };
            // fitted が各対の区間からはみ出した長さを足す。該当部分は片方の半分の中で連続する。
            const std::size_t first = right ? x.size() - half
                                            : std::lower_bound(x.begin(), x.begin() + half, fitted, less) - x.begin();
            const std::size_t last = right ? std::lower_bound(middle, x.end(), fitted, less) - x.begin() : half;
            const auto count = last - first;
            // 反対側の半分だけでも count * gap の費用がかかる。以下の差はこの積以下。
            if (count != 0 && gap > std::numeric_limits<Cost>::max() / count)
            {
                throw std::overflow_error("GroupedIsotonicL1: cost overflow");
            }
            const Cost target = (static_cast<Cost>(fitted) - static_cast<Cost>(shift)) * count;
            const Cost observed = prefix[last] - prefix[first];
            const Cost excess = right ? target - observed : observed - target;
            return add(add(base, (x.size() % 2) * gap), add(excess, excess));
        }
    };
    std::vector<Group> groups_;

    struct View
    {
        const Group *group;
        Value shift, center;
    };

    // 2列なら、先頭 rank 個に左の列を何個含めるかだけを二分探索する。
    static Value select_pair(const View &left, const View &right, std::size_t rank)
    {
        const auto &x = left.group->x;
        const auto &y = right.group->x;
        std::size_t lo = rank - std::min(rank, y.size());
        std::size_t hi = std::min(rank, x.size());
        while (lo < hi)
        {
            const auto i = std::midpoint(lo, hi);
            if (x[i] + left.shift < y[rank - i - 1] + right.shift)
            {
                lo = i + 1;
            }
            else
            {
                hi = i;
            }
        }
        // 左の中央値が右より大きいときだけ呼ぶ。先頭 rank 個に右の最小値が必ず入る。
        const auto last = y[rank - lo - 1] + right.shift;
        return lo == 0 ? last : std::max(x[lo - 1] + left.shift, last);
    }

    // 併合する列は2本以上。rank > 1 なら、捨てる最後の値も厳密に rank 番目より前に置ける。
    static Value select(std::span<const View> views, std::int64_t total)
    {
        auto rank = static_cast<Cost>(total / 2 + total % 2);
        if (views.size() == 2)
        {
            return select_pair(views[0], views[1], static_cast<std::size_t>(rank));
        }
        std::array<std::size_t, kSmall> start{};
        // ほかの列を全て前に置いても順位に届かない部分は、最初にまとめて除く。
        const auto keep = static_cast<Cost>(total) - rank + 1;
        for (std::size_t i = 0; i < views.size(); ++i)
        {
            const auto size = views[i].group->x.size();
            if (size > keep)
            {
                start[i] = static_cast<std::size_t>(size - keep);
                rank -= start[i];
                break;
            }
        }
        for (;;)
        {
            const auto step = std::max<Cost>(1, rank / views.size());
            Value best = std::numeric_limits<Value>::max();
            std::size_t chosen = 0;
            for (std::size_t i = 0; i < views.size(); ++i)
            {
                const auto &x = views[i].group->x;
                if (step <= x.size() - start[i])
                {
                    const auto value = x[start[i] + step - 1] + views[i].shift;
                    if (value <= best)
                    {
                        best = value;
                        chosen = i;
                    }
                }
            }
            if (step == rank)
            {
                return best;
            }
            start[chosen] += static_cast<std::size_t>(step);
            rank -= step;
        }
    }

    static Cost pava(std::span<const View> views, std::span<Value> values)
    {
        struct Block
        {
            std::size_t first;
            std::int64_t count;
            Value center;
        };
        std::array<Block, kSmall> blocks;
        std::size_t top = 0;
        for (std::size_t i = 0; i < views.size(); ++i)
        {
            Block cur{i, static_cast<std::int64_t>(views[i].group->x.size()), views[i].center};
            // 中央値が連続して下がる間は、まとめて1回だけ併合後の中央値を求める。
            while (i + 1 < views.size() && views[i].center > views[i + 1].center)
            {
                cur.count += static_cast<std::int64_t>(views[++i].group->x.size());
            }
            if (i != cur.first)
            {
                cur.center = select(views.subspan(cur.first, i + 1 - cur.first), cur.count);
            }
            while (top && blocks[top - 1].center > cur.center)
            {
                const auto &left = blocks[--top];
                cur.first = left.first;
                cur.count += left.count;
                cur.center = select(views.subspan(cur.first, i + 1 - cur.first), cur.count);
            }
            blocks[top++] = cur;
        }
        Cost cost = 0;
        std::size_t end = views.size();
        while (top)
        {
            const auto &block = blocks[--top];
            while (end > block.first)
            {
                const auto &view = views[--end];
                cost = add(cost, view.group->loss(view.shift, view.center, block.center));
                if (!values.empty())
                {
                    values[end] = block.center;
                }
            }
        }
        return cost;
    }

    struct Window
    {
        std::size_t first, last, pivot;
    };

    static Cost constant_fit(std::span<const View> views, std::span<Value> values, Value center)
    {
        std::fill(values.begin(), values.end(), center);
        Cost cost = 0;
        for (const auto &view : views)
        {
            cost = add(cost, view.group->loss(view.shift, view.center, center));
        }
        return cost;
    }

    // 値が mid 以下になる接頭辞のうち、傾きの和が最大となる最長のものを選ぶ。
    static Cost divide(std::span<const View> views, std::span<Value> values, Value lo, Value hi,
                       std::span<Window> windows, bool try_shrink = true)
    {
        if (lo == hi)
        {
            return constant_fit(views, values, lo);
        }
        if (views.size() <= kSmall)
        {
            return pava(views, values);
        }
        auto mid = std::midpoint(lo, hi);
        Value slope = 0, best = 0;
        std::size_t split = 0;
        for (std::size_t i = 0; i < views.size(); ++i)
        {
            const auto &[group, shift, center] = views[i];
            if (windows.empty())
            {
                slope += center <= mid ? 1 : -1;
            }
            else
            {
                const auto &x = group->x;
                auto &w = windows[i];
                const auto at = std::upper_bound(x.begin() + w.first, x.begin() + w.last, mid,
                                                 [shift](Value query, Value value) { return query < value + shift; });
                slope += static_cast<Value>(at - x.begin()) - static_cast<Value>(x.end() - at);
                w.pivot = static_cast<std::size_t>(at - x.begin());
            }
            if (slope >= best)
            {
                best = slope;
                split = i + 1;
            }
        }
        // 各項は片側だけへ進む。中央値を絞るたびに、次に二分探索する範囲も狭くなる。
        for (std::size_t i = 0; i < windows.size(); ++i)
        {
            (i < split ? windows[i].last : windows[i].first) = windows[i].pivot;
        }
        // 項が全て片側に残ったら、次の観測値まで境界を進めても答えは変わらない。
        // 幅の広い部分だけで試し、項を分けられるまでは再び走査しない。
        const bool divided = split != 0 && split != views.size();
        if (!windows.empty() && try_shrink && !divided && static_cast<Cost>(hi) - static_cast<Cost>(lo) > (Cost{1} << 31))
        {
            const bool left = split != 0;
            Value bound = left ? lo : hi;
            for (std::size_t i = 0; i < views.size(); ++i)
            {
                if (const auto &w = windows[i]; w.first != w.last)
                {
                    const auto &view = views[i];
                    const auto value = view.group->x[left ? w.last - 1 : w.first] + view.shift;
                    bound = left ? std::max(bound, value) : std::min(bound, value);
                }
            }
            mid = left ? bound : bound - 1;
        }
        const auto pivot = windows.empty() ? 0 : split;
        const auto offset = values.empty() ? 0 : split;
        Cost cost = 0;
        if (split != 0)
        {
            cost = divide(views.first(split), values.first(offset), lo, mid, windows.first(pivot), divided);
        }
        if (split != views.size())
        {
            cost = add(cost, divide(views.subspan(split), values.subspan(offset), mid + 1, hi, windows.subspan(pivot), divided));
        }
        return cost;
    }

    Cost solve(std::span<const Term> terms, std::span<Value> values) const
    {
        std::array<View, kSmall> small;
        std::vector<View> large;
        if (terms.size() > kSmall)
        {
            large.resize(terms.size());
        }
        std::span<View> views = large.empty() ? std::span<View>(small).first(terms.size()) : std::span<View>(large);
        Value total = 0;
        bool sorted = true;
        Value lo = std::numeric_limits<Value>::max(), hi = std::numeric_limits<Value>::min();
        for (std::size_t i = 0; i < terms.size(); ++i)
        {
            const auto [id, shift] = terms[i];
#ifndef SKIP_RUNTIME_CHECKS
            if (id >= size())
            {
                throw std::out_of_range("GroupedIsotonicL1: group out of range");
            }
#endif
            const auto &group = groups_[id];
            total = detail::grouped_isotonic_size(total, group.x.size());
            const Value center = group.median(shift);
            views[i] = {&group, shift, center};
            sorted = sorted && hi <= center;
            lo = std::min(lo, center);
            hi = std::max(hi, center);
        }
        if (sorted)
        {
            Cost cost = 0;
            for (std::size_t i = 0; i < views.size(); ++i)
            {
                cost = add(cost, views[i].group->base);
                if (!values.empty())
                {
                    values[i] = views[i].center;
                }
            }
            return cost;
        }
        // 端の組だけで全体の下側中央値を決められ、残りの観測値が全て逆側にある場合。
        const auto &first = views.front(), &last = views.back();
        const auto half = static_cast<Cost>(total) / 2;
        const auto rank = (static_cast<Cost>(total) - 1) / 2;
        if (first.group->x.size() > half)
        {
            const auto lower = first.group->x[first.group->x.size() - half - 1] + first.shift;
            if (std::all_of(views.begin() + 1, views.end(), [lower](const View &v) {
                    return v.group->x.back() + v.shift <= lower;
                }))
            {
                return constant_fit(views, values, lower);
            }
        }
        else if (last.group->x.size() > rank)
        {
            const auto upper = last.group->x[rank] + last.shift;
            if (std::all_of(views.begin(), views.end() - 1, [upper](const View &v) {
                    return v.group->x.front() + v.shift >= upper;
                }))
            {
                return constant_fit(views, values, upper);
            }
        }
        if (large.empty())
        {
            return pava(views, values);
        }
        std::vector<Window> windows;
        if (static_cast<Cost>(total) > terms.size())
        {
            windows.reserve(views.size());
            for (const auto &view : views)
            {
                windows.push_back({0, view.group->x.size(), 0});
            }
        }
        return divide(views, values, lo, hi, windows);
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
