#include <algorithm>
#include <bit>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#ifndef SIRKIT_ORTHOGONAL_RANGE_INDEX_DEFINED
#define SIRKIT_ORTHOGONAL_RANGE_INDEX_DEFINED
namespace detail
{
inline void check_orthogonal_range_size(std::size_t count)
{
    if (count > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("OrthogonalRangeIndex size");
    }
}
}
class OrthogonalRangeIndex
{
    using I = std::int64_t;
    using U = std::uint64_t;
    using Rank = std::uint32_t;
    static constexpr U key(I value) noexcept
    {
        return static_cast<U>(value) ^ (U{1} << 63);
    }
    struct Axis
    {
        U first{}, last{};
        Rank size{};
        int shift{};
        std::vector<U> sorted;
        std::vector<Rank> prefix;
        std::vector<std::size_t> build(const std::vector<U> &values)
        {
            auto order = RadixSortOrder(values);
            size = static_cast<Rank>(values.size());
            first = values[order.front()];
            last = values[order.back()];
            const U span = last - first;
            if (span > 2 * U(size))
            {
                // 幅の広い軸だけ座標を残し、上位ビットで探索区間を絞る。
                shift = static_cast<int>(std::bit_width(span)) -
                        std::max(1, static_cast<int>(std::bit_width(size)) - 3);
                sorted.resize(size);
                for (std::size_t i = 0; i < size; ++i)
                {
                    sorted[i] = values[order[i]];
                }
            }
            // 各区画より前にある点の数。shift が 0 なら各整数に直接対応する。
            prefix.resize(static_cast<std::size_t>(span >> shift) + 1);
            Rank p = 0;
            for (std::size_t i = 1; i < prefix.size(); ++i)
            {
                const U limit = first + (U(i) << shift);
                while (values[order[p]] < limit)
                {
                    ++p;
                }
                prefix[i] = p;
            }
            return order;
        }
        Rank lower(U v) const
        {
            if (v <= first)
            {
                return 0;
            }
            if (v > last)
            {
                return size;
            }
            const std::size_t b = static_cast<std::size_t>((v - first) >> shift);
            const Rank lo = prefix[b];
            if (!shift)
            {
                return lo;
            }
            const Rank hi = b + 1 < prefix.size() ? prefix[b + 1] : size;
            return static_cast<Rank>(std::lower_bound(sorted.begin() + lo, sorted.begin() + hi, v) - sorted.begin());
        }
        Rank upper(U v) const
        {
            if (v >= last)
            {
                return size;
            }
            return lower(v + 1);
        }
        static constexpr U diff(U x, U y)
        {
            return std::max(x, y) - std::min(x, y);
        }
        U farthest(U v) const
        {
            return std::max(diff(v, first), diff(v, last));
        }
    };
    struct Range
    {
        Rank left, right, lo, hi;
    };
    static constexpr std::size_t direct_limit = 32;
    std::vector<std::pair<I, I>> small_;
    Axis x_, y_;
    std::vector<int> ids_;
    WaveletMatrix<Rank> wm_;

    std::size_t inside(Range q) const
    {
        if (q.left >= q.right || q.lo >= q.hi)
        {
            return 0;
        }
        if (q.right - q.left == size())
        {
            return q.hi - q.lo;
        }
        if (q.hi - q.lo == size())
        {
            return q.right - q.left;
        }
        return wm_.range_freq(q.left, q.right, q.lo, q.hi);
    }
    static constexpr U minus(U v, U r)
    {
        return v - std::min(v, r);
    }
    static constexpr U plus(U v, U r)
    {
        return v + std::min(~v, r);
    }

public:
    using Point = std::pair<I, I>;
    struct Box
    {
        I x_min = std::numeric_limits<I>::min(), x_max = std::numeric_limits<I>::max();
        I y_min = std::numeric_limits<I>::min(), y_max = std::numeric_limits<I>::max();
    };

private:
    Range ranks(Box box) const
    {
        if (empty())
        {
            return {};
        }
        return {y_.lower(key(box.y_min)), y_.upper(key(box.y_max)), x_.lower(key(box.x_min)), x_.upper(key(box.x_max))};
    }

public:
    explicit OrthogonalRangeIndex(const std::vector<Point> &points = {})
    {
        const std::size_t n = points.size();
        detail::check_orthogonal_range_size(n);
        if (!n)
        {
            return;
        }
        if (n <= direct_limit)
        {
            small_ = points;
        }
        std::vector<Rank> values;
        {
            std::vector<U> tmp(n);
            std::vector<Rank> xr(n);
            ids_.resize(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                tmp[i] = key(points[i].first);
            }
            {
                const auto order = x_.build(tmp);
                for (std::size_t i = 0; i < n; ++i)
                {
                    ids_[i] = static_cast<int>(order[i]);
                    xr[order[i]] = static_cast<Rank>(i);
                }
            }
            for (std::size_t i = 0; i < n; ++i)
            {
                tmp[i] = key(points[i].second);
            }
            // y順の列の各要素は、xが等しい点を入力順に区別した順位。
            const auto order = y_.build(tmp);
            values.resize(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                values[i] = xr[order[i]];
            }
        }
        wm_ = WaveletMatrix<Rank>(values);
    }
    OrthogonalRangeIndex(const OrthogonalRangeIndex &) = default;
    OrthogonalRangeIndex(OrthogonalRangeIndex &&other) noexcept = default;
    OrthogonalRangeIndex &operator=(OrthogonalRangeIndex rhs) noexcept
    {
        std::swap(x_, rhs.x_);
        std::swap(y_, rhs.y_);
        ids_.swap(rhs.ids_);
        small_.swap(rhs.small_);
        wm_.swap(rhs.wm_);
        return *this;
    }
    std::size_t size() const noexcept
    {
        return wm_.size();
    }
    bool empty() const noexcept
    {
        return wm_.empty();
    }
    std::size_t count(Box box) const
    {
        return inside(ranks(box));
    }
    std::optional<int> kth_x(Box box, std::size_t k) const
    {
        const auto q = ranks(box);
        if (q.left >= q.right || q.lo >= q.hi || k >= q.hi - q.lo)
        {
            return std::nullopt;
        }
        if (q.right - q.left == size())
        {
            return ids_[q.lo + k];
        }
        const std::size_t skipped = q.lo ? wm_.count_less(q.left, q.right, q.lo) : 0;
        if (k >= q.right - q.left - skipped)
        {
            return std::nullopt;
        }
        const auto r = wm_.kth_smallest(q.left, q.right, skipped + k);
        if (r >= q.hi)
        {
            return std::nullopt;
        }
        return ids_[r];
    }
    std::optional<U> kth_linf_distance(Point center, std::size_t k) const
    {
        if (k >= size())
        {
            return std::nullopt;
        }
        const U a = key(center.first), b = key(center.second);
        U lo = 0, hi = std::max(x_.farthest(a), y_.farthest(b));
        if (k + 1 == size())
        {
            return hi;
        }
        if (!small_.empty()) // 座標の幅にかかわらず全点の距離を直接比べる。
        {
            std::array<U, direct_limit> radii;
            for (std::size_t i = 0; i < size(); ++i)
            {
                const auto [x, y] = small_[i];
                radii[i] = std::max(Axis::diff(a, key(x)), Axis::diff(b, key(y)));
            }
            std::nth_element(radii.begin(), radii.begin() + k, radii.begin() + size());
            return radii[k];
        }
        while (lo < hi)
        {
            const U r = lo + (hi - lo) / 2;
            const auto num = inside({y_.lower(minus(b, r)), y_.upper(plus(b, r)), x_.lower(minus(a, r)), x_.upper(plus(a, r))});
            if (num > k)
            {
                hi = r;
            }
            else
            {
                lo = r + 1;
            }
        }
        return lo;
    }
};
#endif
