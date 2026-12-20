// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Range_Parallel_Union_Find.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_parallel_union_find.md
//
// API一覧
// RangeParallelUnionFind(n=0): n頂点を独立成分として構築。O(n+1)時間・領域、n<=INT_MAX。
// merge_range(a,b,len[,on_merge]): 各i in [0,len)で頂点a+iとb+iを併合し、新規結合数を返す。
// on_merge(keep, absorbed)は実際の成分結合の直後に1回呼ぶ。再入更新は不可。例外時は完了済みの結合を保つ。
// merge(a,b)/unite(a,b): 1組だけ結合し、新規結合かを返す／戻り値なし。
// root(i)/leader(i)、same(a,b)/issame(a,b)、size(i)は通常のUnionFindと同じ。償却O(α(n+1))。
// size()/empty()/component_count(): 全頂点数、空判定、成分数。各O(1)。
// 最大処理区間長K、操作数QでO((n log(K+2)+Q)α(n+1))時間、O(n log(K+2))領域。
// レベルhは8^h長の有効開始位置n-8^h+1個を確保する。既知の周期で結合済みの範囲を省く。
// 空区間・重なった区間も可。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_PARALLEL_UNION_FIND_DEFINED
#define SIRKIT_RANGE_PARALLEL_UNION_FIND_DEFINED

class RangeParallelUnionFind
{
public:
    explicit RangeParallelUnionFind(std::size_t n = 0)
    {
        if (n > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        {
            throw std::length_error("RangeParallelUnionFind: too many vertices");
        }
        levels_.emplace_back(n, -1);
        components_ = static_cast<int>(n);
        direct_remaining_ = 2 * n;
        uniform_ = {components_ / 2, components_ / 2 + 1, 1};
    }

    RangeParallelUnionFind(const RangeParallelUnionFind &) = default;
    RangeParallelUnionFind &operator=(const RangeParallelUnionFind &) = default;

    RangeParallelUnionFind(RangeParallelUnionFind &&other) noexcept
        : levels_(std::move(other.levels_)), components_(std::exchange(other.components_, 0)),
          direct_remaining_(other.direct_remaining_), uniform_(other.uniform_), checked_components_(other.checked_components_),
          last_(other.last_),
          periods_(std::exchange(other.periods_, {})), recent_(std::exchange(other.recent_, 0))
    {
        other.levels_.clear();
    }

    RangeParallelUnionFind &operator=(RangeParallelUnionFind &&other) noexcept
    {
        if (this != &other)
        {
            levels_ = std::move(other.levels_);
            components_ = std::exchange(other.components_, 0);
            direct_remaining_ = other.direct_remaining_;
            uniform_ = other.uniform_;
            last_ = other.last_;
            checked_components_ = other.checked_components_;
            periods_ = std::exchange(other.periods_, {});
            recent_ = std::exchange(other.recent_, 0);
            other.levels_.clear();
        }
        return *this;
    }

    template <class OnMerge>
    int merge_range(int a, int b, int length, OnMerge &&on_merge)
    {
        CheckRanges(a, b, length);
        if (components_ == 1 || length == 0 || a == b)
        {
            return 0;
        }

        return MergeNonempty(a, b, length, on_merge);
    }

private:
    template <class OnMerge>
    int MergeNonempty(int a, int b, int length, OnMerge &on_merge)
    {
        if (length < 8)
        {
            int count = 0;
            for (int i = 0; i < length; ++i)
            {
                count += MergeBlock(0, a + i, b + i, on_merge);
            }
            return count;
        }
        if (length < 128)
        {
            if (a == last_.a && b == last_.b && length <= last_.length)
            {
                return 0;
            }
            // 成分が少なくなったら、中央を含む連続した同一成分の範囲を再利用する。
            if (components_ <= size() / 512)
            {
                const int first = std::min(a, b), end = std::max(a, b) + length;
                const auto &known = periods_[recent_];
                if (known.start <= first && end <= known.end &&
                    (a - b) % known.step == 0)
                {
                    return 0;
                }
                if (checked_components_ != components_)
                {
                    ExtendPeriod(uniform_);
                    checked_components_ = components_;
                }
                if (uniform_.start <= first && end <= uniform_.end)
                {
                    return 0;
                }
            }
            const int changes = MergeSpan(a, b, length, on_merge);
            // 通知がすべて正常に終わった範囲だけを記録する。
            last_ = {a, b, length};
            return changes;
        }

        const int first = std::min(a, b), second = std::max(a, b);
        const int distance = second - first, end = second + length;
        const auto &known = periods_[recent_];
        if (known.start <= first && end <= known.end && distance % known.step == 0)
        {
            return 0;
        }
        // 区間全体が既存の一ブロックなら、対応が確定しているか直接確認できる。
        if (std::has_single_bit(static_cast<unsigned>(length)))
        {
            const auto bits = std::countr_zero(static_cast<unsigned>(length));
            const auto level = bits / kBranchBits;
            if (bits % kBranchBits == 0 && level < levels_.size() &&
                Find(levels_[level], a) == Find(levels_[level], b))
            {
                return 0;
            }
        }
        int prefix = 0, suffix = 0, representatives = 0, saved = 0;
        std::size_t best = recent_, weakest = recent_;
        for (std::size_t step = 0; step < periods_.size(); ++step)
        {
            const auto slot = (recent_ + step) % periods_.size();
            const auto &period = periods_[slot];
            if (period.pair_count() < periods_[weakest].pair_count())
            {
                weakest = slot;
            }
            const int left = std::clamp(period.start - first, 0, length);
            const int right = std::clamp(period.end - second, 0, length);
            if (right - left <= saved)
            {
                continue;
            }
            // Inside this interval the pair of components repeats every period.step.
            const int needed = distance % period.step == 0 ? 0 : std::min(period.step, right - left);
            if (right - left - needed > saved)
            {
                prefix = left;
                suffix = right;
                representatives = needed;
                saved = right - left - needed;
                best = slot;
                if (saved == length)
                {
                    recent_ = best;
                    return 0;
                }
            }
        }

        int result;
        if (saved != 0)
        {
            result = MergeSpan(a, b, prefix + representatives, on_merge);
            result += MergeSpan(a + suffix, b + suffix, length - suffix, on_merge);
        }
        else
        {
            result = MergeSpan(a, b, length, on_merge);
        }
        RememberPeriod({first, end, distance}, best, weakest);
        return result;
    }

public:
    int merge_range(int a, int b, int length)
    {
        return merge_range(a, b, length, [](int, int)
                           {
                           });
    }

    bool merge(int a, int b)
    {
        return merge_range(a, b, 1) != 0;
    }

    void unite(int a, int b)
    {
        (void)merge(a, b);
    }

    [[nodiscard]] int root(int i)
    {
        CheckIndex(i);
        return Find(levels_.front(), i);
    }

    [[nodiscard]] int leader(int i)
    {
        return root(i);
    }

    [[nodiscard]] bool same(int a, int b)
    {
        CheckIndex(a);
        CheckIndex(b);
        return Find(levels_.front(), a) == Find(levels_.front(), b);
    }

    [[nodiscard]] bool issame(int a, int b)
    {
        return same(a, b);
    }

    [[nodiscard]] int size(int i)
    {
        const auto representative = root(i);
        return -levels_.front()[representative];
    }

    [[nodiscard]] int size() const noexcept
    {
        return levels_.empty() ? 0 : static_cast<int>(levels_.front().size());
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return size() == 0;
    }

    [[nodiscard]] int component_count() const noexcept
    {
        return components_;
    }

private:
    static constexpr unsigned kBranchBits = 3;
    struct Period
    {
        int start = 0, end = 0, step = 1;
        [[nodiscard]] int pair_count() const noexcept { return end - start - step; }
    };

    std::vector<std::vector<int>> levels_;
    int components_ = 0;
    std::size_t direct_remaining_ = 0;
    Period uniform_;
    int checked_components_ = 0;
    struct Span
    {
        int a = 0, b = 0, length = 0;
    };
    Span last_;
    std::array<Period, 4> periods_{};
    std::size_t recent_ = 0;

    void ExtendPeriod(Period &period) noexcept
    {
        auto &parents = levels_.front();
        while (period.start > 0 && Find(parents, period.start - 1) == Find(parents, period.start + period.step - 1))
        {
            --period.start;
        }
        const int n = size();
        while (period.end < n && Find(parents, period.end - period.step) == Find(parents, period.end))
        {
            ++period.end;
        }
    }

    void RememberPeriod(Period addition, std::size_t preferred, std::size_t weakest) noexcept
    {
        // Callbacks have completed. Both spans are now known to be periodic.
        for (std::size_t step = 0; step < periods_.size(); ++step)
        {
            const auto slot = (preferred + step) % periods_.size();
            auto &period = periods_[slot];
            const auto overlap = std::min(addition.end, period.end) - std::max(addition.start, period.start);
            if (overlap < std::max(addition.step, period.step))
            {
                continue;
            }
            int common = std::min(addition.step, period.step);
            const auto larger = std::max(addition.step, period.step);
            const auto remainder = larger % common;
            if (remainder != 0)
            {
                // Fine–Wilf guarantees the gcd period at this overlap length.
                if (overlap < std::int64_t{larger} + common - 1)
                {
                    continue;
                }
                common = std::gcd(common, remainder);
            }
            period = {std::min(period.start, addition.start), std::max(period.end, addition.end), common};
            ExtendPeriod(period);
            recent_ = slot;
            return;
        }
        if (addition.pair_count() > periods_[weakest].pair_count())
        {
            ExtendPeriod(addition);
            periods_[weakest] = addition;
            recent_ = weakest;
        }
    }

    template <class OnMerge>
    int MergeSpan(int a, int b, int length, OnMerge &on_merge)
    {
        if (length == 0)
        {
            return 0;
        }
        int result = 0;
        // 長い区間を直接走査する総量を2n組に制限し、上位段の構築を遅らせる。
        if (length >= 128 && length >= size() / 16 && static_cast<std::size_t>(length) <= direct_remaining_)
        {
            direct_remaining_ -= length;
            for (int i = 0; i < length; ++i)
            {
                result += MergeBlock(0, a + i, b + i, on_merge);
            }
            return result;
        }
        const auto level = (std::bit_width(static_cast<unsigned>(length)) - 1) / kBranchBits;
        const int n = size();
        while (levels_.size() <= level)
        {
            const auto width = std::size_t{1} << (kBranchBits * levels_.size());
            levels_.emplace_back(static_cast<std::size_t>(n) - width + 1, -1);
        }
        const int width = 1 << (kBranchBits * level);
        const int tail = length - width;
        for (int offset = 0; offset < tail; offset += width)
        {
            result += MergeBlock(level, a + offset, b + offset, on_merge);
        }
        return result + MergeBlock(level, a + tail, b + tail, on_merge);
    }

    void CheckIndex(int i) const
    {
        (void)i;
#ifndef SKIP_RUNTIME_CHECKS
        if (i < 0 || i >= size())
        {
            throw std::out_of_range("RangeParallelUnionFind: invalid vertex");
        }
#endif
    }

    void CheckRanges(int a, int b, int length) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        const int n = size();
        if (length < 0 || length > n || a < 0 || b < 0 || a > n - length || b > n - length)
        {
            throw std::out_of_range("RangeParallelUnionFind: invalid range");
        }
#else
        (void)a;
        (void)b;
        (void)length;
#endif
    }

    static int Find(std::vector<int> &parents, int i) noexcept
    {
        while (parents[i] >= 0)
        {
            const int next = parents[i];
            if (parents[next] < 0)
            {
                return next;
            }
            i = parents[i] = parents[next];
        }
        return i;
    }

    template <class OnMerge>
    int MergeBlock(unsigned level, int a, int b, OnMerge &on_merge)
    {
        auto &parents = levels_[level];
        auto keep = Find(parents, a);
        auto absorbed = Find(parents, b);
        if (keep == absorbed)
        {
            return 0;
        }
        if (parents[keep] > parents[absorbed])
        {
            std::swap(keep, absorbed);
        }

        int count = 1;
        if (level != 0)
        {
            // 通知が例外を送出しても、未完了のブロックを結合済みにしない。
            const unsigned child = level - 1;
            const int width = 1 << (kBranchBits * child);
            count = 0;
            for (int i = 0; i < (1 << kBranchBits); ++i)
            {
                const int offset = i * width;
                count += MergeBlock(child, a + offset, b + offset, on_merge);
                if (components_ == 1)
                {
                    break;
                }
            }
        }

        parents[keep] += parents[absorbed];
        parents[absorbed] = keep;
        if (level == 0)
        {
            --components_;
            on_merge(keep, absorbed);
        }
        return count;
    }
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
