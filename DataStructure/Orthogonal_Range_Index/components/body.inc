#include <algorithm>
#include <array>
#include <bit>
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
        // place(i, r) に入力番号 i と座標順の順位 r を渡す。同じ座標なら入力順を保つ。
        template <class Get, class Place>
        void build(Rank n, Get get, Place place)
        {
            size = n;
            const U span = last - first;
            if (span <= 2 * static_cast<U>(n))
            {
                // 累積和は各座標の直後の順位。末尾から配置すると先頭の順位が残る。
                prefix.resize(static_cast<std::size_t>(span) + 1);
                if (span == 0)
                {
                    for (Rank i = 0; i < n; ++i)
                    {
                        place(i, i);
                    }
                    return;
                }
                for (Rank i = 0; i < n; ++i)
                {
                    ++prefix[get(i) - first];
                }
                for (std::size_t i = 1; i < prefix.size(); ++i)
                {
                    prefix[i] += prefix[i - 1];
                }
                for (Rank i = n; i > 0; --i)
                {
                    place(i - 1, --prefix[get(i - 1) - first]);
                }
                return;
            }
            // 幅が広い場合は座標順の列を残し、上位ビットで探索区間を絞る。
            std::vector<U> values(n);
            for (Rank i = 0; i < n; ++i)
            {
                values[i] = get(i);
            }
            if (std::is_sorted(values.begin(), values.end()))
            {
                sorted = std::move(values);
                for (Rank i = 0; i < n; ++i)
                {
                    place(i, i);
                }
            }
            else
            {
                const auto order = RadixSortOrder(values);
                sorted.resize(n);
                for (Rank i = 0; i < n; ++i)
                {
                    sorted[i] = values[order[i]];
                }
                for (Rank i = 0; i < n; ++i)
                {
                    place(static_cast<Rank>(order[i]), i);
                }
            }
            first = sorted.front();
            last = sorted.back();
            shift = static_cast<int>(std::bit_width(last - first)) -
                    std::max(1, static_cast<int>(std::bit_width(n)) - 3);
            prefix.resize(static_cast<std::size_t>((last - first) >> shift) + 2);
            prefix.back() = n;
            Rank p = 0;
            for (std::size_t i = 1; i + 1 < prefix.size(); ++i)
            {
                const U limit = first + (static_cast<U>(i) << shift);
                while (sorted[p] < limit)
                {
                    ++p;
                }
                prefix[i] = p;
            }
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
            const Rank hi = prefix[b + 1];
            // 小さい区画は比較結果を足して分岐を減らす。
            if (hi - lo <= 16)
            {
                Rank rank = lo;
                for (Rank i = lo; i < hi; ++i)
                {
                    rank += sorted[i] < v;
                }
                return rank;
            }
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
        // 整列済みの座標があれば、いま含む両端まで半径を縮める。
        U inner(U center, U radius, Rank lo, Rank hi) const
        {
            return shift ? std::max(diff(center, sorted[lo]), diff(center, sorted[hi - 1])) : radius;
        }
        // 幅の広い軸では、次の座標まで飛ばす。全点が入っていれば上限値を返す。
        U outer(U center, U radius, Rank lo, Rank hi) const
        {
            constexpr U inf = std::numeric_limits<U>::max();
            if (!shift)
            {
                return hi - lo == size ? inf : radius + 1;
            }
            const U l = lo ? center - sorted[lo - 1] : inf;
            const U r = hi < size ? sorted[hi] - center : inf;
            return std::min(l, r);
        }
        U coordinate(Rank rank) const
        {
            if (shift)
            {
                return sorted[rank];
            }
            const auto next = std::upper_bound(prefix.begin(), prefix.end(), rank);
            return first + static_cast<U>(next - prefix.begin() - 1);
        }
        // この軸だけで測った k 番目の距離を求め、探索の下限 lo 以上に切り上げる。
        // 座標順の列を持つ軸では、中心の左側から選ぶ個数を二分探索する。
        // 左で次に選ぶ距離が右で選んだ最大距離より小さい間は、左の個数を増やす。
        U select_distance(U center, Rank k, U lo, U hi) const
        {
            if (center <= first || center >= last)
            {
                const auto rank = center <= first ? k : size - 1 - k;
                return std::max(lo, diff(center, coordinate(rank)));
            }
            if (!shift)
            {
                while (lo < hi)
                {
                    const U r = lo + (hi - lo) / 2;
                    if (upper(plus(center, r)) - lower(minus(center, r)) > k)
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
            const Rank p = lower(center), right = size - p, need = k + 1;
            Rank l = need > right ? need - right : 0;
            Rank r = std::min(p, need);
            while (l < r)
            {
                const Rank m = l + (r - l) / 2;
                if (center - sorted[p - m - 1] < sorted[p + need - m - 1] - center)
                {
                    l = m + 1;
                }
                else
                {
                    r = m;
                }
            }
            if (l)
            {
                lo = std::max(lo, center - sorted[p - l]);
            }
            if (l < need)
            {
                lo = std::max(lo, sorted[p + need - l - 1] - center);
            }
            return lo;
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
    bool descending_{};
    U origin_x_{}, origin_y_{}, nearest_{};
    std::vector<Rank> grid_;

    // 座標の幅がともに小さい場合は、点数を二次元累積和から直接求める。
    void prepare_dense(const std::vector<std::pair<I, I>> &points)
    {
        const U columns = x_.last - x_.first + 2, rows = y_.last - y_.first + 2;
        // 先頭の空行と空列を含めても表が入力点数以下なら用意する。
        if (!wm_.empty() && columns <= points.size() / rows)
        {
            grid_.resize(columns * rows);
            for (const auto &[x, y] : points)
            {
                ++grid_[(key(y) - y_.first + 1) * columns + (key(x) - x_.first + 1)];
            }
            for (U i = 1; i < rows; ++i)
            {
                Rank count = 0;
                for (U j = 1; j < columns; ++j)
                {
                    count += grid_[i * columns + j];
                    grid_[i * columns + j] = grid_[(i - 1) * columns + j] + count;
                }
            }
            return;
        }
        // 外接矩形の中心から最近点までの距離は、三角不等式で探索の下限を決めるのに使う。
        origin_x_ = x_.first + (x_.last - x_.first) / 2;
        origin_y_ = y_.first + (y_.last - y_.first) / 2;
        nearest_ = std::numeric_limits<U>::max();
        for (const auto &[x, y] : points)
        {
            const auto d = std::max(Axis::diff(key(x), origin_x_), Axis::diff(key(y), origin_y_));
            nearest_ = std::min(nearest_, d);
        }
    }

    Rank grid_count(U x_min, U x_max, U y_min, U y_max) const
    {
        const U columns = x_.last - x_.first + 2;
        const U left = minus(x_min, x_.first), right = minus(std::min(x_max, x_.last), x_.first) + (x_max >= x_.first);
        const U low = minus(y_min, y_.first), high = minus(std::min(y_max, y_.last), y_.first) + (y_max >= y_.first);
        if (left >= right || low >= high)
        {
            return 0;
        }
        const auto row = [&](U y)
        {
            return grid_[columns * y + right] - grid_[columns * y + left];
        };
        return row(high) - row(low);
    }

    // x 順に見て y が単調なら、両軸の条件を x 順位の共通区間に置き換えられる。
    void restrict_x(Range &q) const
    {
        const auto n = static_cast<Rank>(size());
        q.lo = std::max(q.lo, descending_ ? n - q.right : q.left);
        q.hi = std::min(q.hi, descending_ ? n - q.left : q.right);
    }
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
        if (wm_.empty())
        {
            restrict_x(q);
            return std::max(q.hi, q.lo) - q.lo;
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
        return {y_.lower(key(box.y_min)), y_.upper(key(box.y_max)), x_.lower(key(box.x_min)), x_.upper(key(box.x_max))};
    }

    // 答えを [lo, hi] に保つ。半径 lo-1 と hi での個数から次の候補を補間する。
    // 個数が不明なら下側は 0、上側は n とし、その値を補間に使わない。
    struct Search
    {
        U lo{}, hi{}, start{};
        Rank below{}, above{};
        // 下限の更新が続くと正、上限なら負。絶対値は連続回数。
        int streak = 0;
        unsigned remaining = 64;

        // 同じ側を続けて更新したら、反対側の重みを半分ずつ減らす。
        // 順位が小さいときは個数比の平方根を 2 のべきで近似する。
        // どちらの結果でも候補数を残り回数で二分探索できる範囲に保つ。
        U probe(Rank k, Rank n)
        {
            const U width = hi - lo;
            U offset = width / 2;
            if (below && above < n)
            {
                const U a = std::max(U{1}, static_cast<U>(k - below + 1) >> std::max(0, -1 - streak));
                const U b = std::max(U{1}, static_cast<U>(above - k) >> std::max(0, streak - 1));
                const U sum = a + b; // sum <= n+1 なので、余りと a の積も 64 ビットに収まる。
                offset = width / sum * a + width % sum * a / sum;
            }
            else if (lo == start && above < n && above / 8 > k)
            {
                const auto bits = static_cast<int>(std::bit_width(above)) - static_cast<int>(std::bit_width(k + 1));
                offset = width >> std::clamp(bits / 2, 1, 4);
            }
            const U half = U{1} << --remaining;
            if (width >= half)
            {
                offset = std::clamp(offset, width - half, half - 1);
            }
            return lo + offset;
        }
    };
    // 片方の座標差が小さければ、他方だけで答えが決まるか先に調べる。
    // 各軸の範囲に入る点数で、正方形に入る点数を上下から抑える。
    U distance_search(U a, U b, Rank k, U fx, U fy) const
    {
        const U dx = Axis::diff(a, std::clamp(a, x_.first, x_.last));
        const U dy = Axis::diff(b, std::clamp(b, y_.first, y_.last));
        const U offset = std::max(Axis::diff(a, origin_x_), Axis::diff(b, origin_y_));
        U lo = std::max(std::max(dx, dy), minus(nearest_, offset));
        U hi = std::max(fx, fy);
        if (lo == hi)
        {
            return hi;
        }
        if (!grid_.empty())
        {
            while (lo < hi)
            {
                const U r = lo + (hi - lo) / 2;
                if (grid_count(minus(a, r), plus(a, r), minus(b, r), plus(b, r)) > k)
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
        if (fy <= std::max(lo, hi / 4))
        {
            lo = x_.select_distance(a, k, lo, hi);
            if (lo >= fy)
            {
                return lo;
            }
            hi = fy;
        }
        else if (fx <= std::max(lo, hi / 4))
        {
            lo = y_.select_distance(b, k, lo, hi);
            if (lo >= fx)
            {
                return lo;
            }
            hi = fx;
        }
        const auto n = static_cast<Rank>(size());
        Search search{lo, hi, lo, 0, n};
        while (search.lo < search.hi)
        {
            const U r = search.probe(k, n);
            const Range q{y_.lower(minus(b, r)), y_.upper(plus(b, r)), x_.lower(minus(a, r)), x_.upper(plus(a, r))};
            const Rank nx = q.hi - q.lo, ny = q.right - q.left;
            Rank count = 0;
            if (std::min(nx, ny) > k)
            {
                count = nx + ny > n + k ? n : static_cast<Rank>(inside(q));
            }
            if (count > k)
            {
                search.streak = std::min(0, search.streak) - 1;
                search.above = count;
                search.hi = std::max(y_.inner(b, r, q.left, q.right), x_.inner(a, r, q.lo, q.hi));
            }
            else
            {
                search.streak = std::max(0, search.streak) + 1;
                search.below = count;
                search.lo = std::min(y_.outer(b, r, q.left, q.right), x_.outer(a, r, q.lo, q.hi));
                if (search.lo >= fx)
                {
                    return y_.select_distance(b, k, search.lo, search.hi);
                }
                if (search.lo >= fy)
                {
                    return x_.select_distance(a, k, search.lo, search.hi);
                }
            }
        }
        return search.lo;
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
        // 両軸とも度数表を使えない幅に達したら打ち切る。正確な両端は整列後に分かる。
        x_.first = x_.last = key(points.back().first);
        y_.first = y_.last = key(points.back().second);
        for (const auto &[x, y] : points)
        {
            x_.first = std::min(x_.first, key(x));
            x_.last = std::max(x_.last, key(x));
            y_.first = std::min(y_.first, key(y));
            y_.last = std::max(y_.last, key(y));
            if (std::min(x_.last - x_.first, y_.last - y_.first) > 2 * static_cast<U>(n))
            {
                break;
            }
        }
        const auto count = static_cast<Rank>(n);
        ids_.resize(n);
        std::vector<Rank> values(n);
        {
            std::vector<Rank> xr(n);
            x_.build(count, [&](Rank i)
                     {
                         return key(points[i].first);
                     },
                     [&](Rank id, Rank position)
                     {
                         ids_[position] = static_cast<int>(id);
                         xr[id] = position;
                     });
            // y順の列の各要素は、xが等しい点を入力順に区別した順位。
            y_.build(count, [&](Rank i)
                     {
                         return key(points[i].second);
                     },
                     [&](Rank id, Rank position)
                     {
                         values[position] = xr[id];
                     });
        }
        // y も単調なら行列を構築せず、照会時に順位の共通区間を求める。
        const auto less_y = [&](int i, int j)
        {
            return points[i].second < points[j].second;
        };
        if (!std::is_sorted(ids_.begin(), ids_.end(), less_y))
        {
            descending_ = std::is_sorted(ids_.rbegin(), ids_.rend(), less_y);
            if (!descending_)
            {
                wm_ = WaveletMatrix<Rank>(values);
            }
        }
        if (n > direct_limit && !x_.shift && !y_.shift)
        {
            prepare_dense(points);
        }
    }

private:
    void swap(OrthogonalRangeIndex &rhs) noexcept
    {
        grid_.swap(rhs.grid_);
        std::swap(descending_, rhs.descending_);
        std::swap(x_, rhs.x_);
        std::swap(y_, rhs.y_);
        ids_.swap(rhs.ids_);
        small_.swap(rhs.small_);
        wm_.swap(rhs.wm_);
        std::swap(origin_x_, rhs.origin_x_);
        std::swap(origin_y_, rhs.origin_y_);
        std::swap(nearest_, rhs.nearest_);
    }

public:
    OrthogonalRangeIndex(const OrthogonalRangeIndex &) = default;
    OrthogonalRangeIndex(OrthogonalRangeIndex &&other) noexcept
    {
        swap(other);
    }
    OrthogonalRangeIndex &operator=(OrthogonalRangeIndex rhs) noexcept
    {
        swap(rhs);
        return *this;
    }
    std::size_t size() const noexcept
    {
        return ids_.size();
    }
    bool empty() const noexcept
    {
        return ids_.empty();
    }
    std::size_t count(Box box) const
    {
        if (empty())
        {
            return 0;
        }
        if (!grid_.empty())
        {
            return grid_count(key(box.x_min), key(box.x_max), key(box.y_min), key(box.y_max));
        }
        return inside(ranks(box));
    }
    // 片方の軸だけで点数が足りなければ、もう一方の検索を省く。
    std::optional<int> kth_x(Box box, std::size_t k) const
    {
        if (k >= size() || key(box.x_min) > x_.last || key(box.y_min) > y_.last || key(box.x_max) < x_.first || key(box.y_max) < y_.first)
        {
            return std::nullopt;
        }
        const Rank lo = x_.lower(key(box.x_min)), hi = x_.upper(key(box.x_max));
        if (lo + k >= hi)
        {
            return std::nullopt;
        }
        Range q{y_.lower(key(box.y_min)), y_.upper(key(box.y_max)), lo, hi};
        if (q.left + k >= q.right)
        {
            return std::nullopt;
        }
        if (q.right - q.left == size())
        {
            return ids_[q.lo + k];
        }
        if (wm_.empty())
        {
            restrict_x(q);
            if (q.lo + k >= q.hi)
            {
                return std::nullopt;
            }
            return ids_[q.lo + k];
        }
        if (q.hi - q.lo == size())
        {
            return ids_[wm_.kth_smallest(q.left, q.right, k)];
        }
        if (q.lo)
        {
            k += wm_.count_less(q.left, q.right, q.lo);
            if (k >= q.right - q.left)
            {
                return std::nullopt;
            }
        }
        const auto r = wm_.kth_smallest(q.left, q.right, k);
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
        const U fx = x_.farthest(a), fy = y_.farthest(b);
        if (k + 1 == size())
        {
            return std::max(fx, fy);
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
        return distance_search(a, b, static_cast<Rank>(k), fx, fy);
    }
};
#endif
