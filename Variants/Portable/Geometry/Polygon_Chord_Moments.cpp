// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Geometry/Polygon_Chord_Moments.cpp
// 参考: https://atcoder.jp/contests/abc472/editorial/24789
// 参考（面積の尺取り法）: https://info.atcoder.jp/entry/algorithm_lectures/convex_polygon
// 参考（面積比の問題）: https://atcoder.jp/contests/abc250/tasks/abc250_f
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/polygon_chord_moments.md
//
// API一覧
// PolygonChordMoments(points): 境界順の整数頂点を前処理。O(n)時間・領域。
// slice(from,to): fromからtoまで入力の順に進み、to→fromの辺で閉じる部分の符号付き面積・重心。O(1)。
// slice_area2(from,to): sliceと同じ部分の符号付き面積の2倍だけをint64_tで返す。O(1)。
// cut_area(p,q): 有向直線p→qの左側に残る面積をlong doubleで返す。相異なる頂点、p!=q。O(log(n+2))時間。
// closest_area_chord(p,q): 全体のp/qに最も近い面積を切り出す対角線。0<=p<=q, q>0。O(n+1)時間・追加O(1)領域。
// Chord{from,to,signed_area2}: 入力順の両端の添字と符号付き面積の2倍。添字は0始まり。n<4ならnullopt。
// total(): 元の多角形の符号付き面積・重心。O(1)。size(): 頂点数。O(1)。
// 結果のsigned_area2は符号付き面積の2倍（正確なint64_t）、centroidは重心座標。面積0はnullopt。
// 頂点はpair<int64_t,int64_t>で|座標|<=10^9。凸多角形を周回順に渡す。時計回りも可。
// slice(i,i)は面積0。最後の頂点に先頭を再掲しない。重心とcut_areaの面積は近似値。
// コピーはO(1)で前処理を共有。移動元は空。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_POLYGON_CHORD_MOMENTS_DEFINED
#define SIRKIT_POLYGON_CHORD_MOMENTS_DEFINED

namespace detail
{
struct PolygonMomentInteger
{
    std::uint64_t low = 0;
    std::uint64_t high = 0;

    PolygonMomentInteger operator+(const PolygonMomentInteger &other) const noexcept
    {
        const auto sum = low + other.low;
        return {sum, high + other.high + static_cast<unsigned>(sum < low)};
    }

    PolygonMomentInteger operator-(const PolygonMomentInteger &other) const noexcept
    {
        return {low - other.low, high - other.high - static_cast<unsigned>(low < other.low)};
    }

    static PolygonMomentInteger FromSigned(std::int64_t value) noexcept
    {
        return {static_cast<std::uint64_t>(value),
                value < 0 ? std::numeric_limits<std::uint64_t>::max() : 0};
    }

    static PolygonMomentInteger Product(std::int64_t a, std::int64_t b) noexcept
    {
        const auto x = Magnitude(a);
        const auto y = Magnitude(b); // |b| <= 2e9
        const auto low_product = (x & 0xffffffffULL) * y;
        const auto high_product = (x >> 32) * y;
        const auto product = PolygonMomentInteger{low_product, 0} +
                             PolygonMomentInteger{high_product << 32, high_product >> 32};
        return (a < 0) == (b < 0) ? product : PolygonMomentInteger{} - product;
    }

    std::int64_t ToSigned() const
    {
        const auto value = std::bit_cast<std::int64_t>(low);
        if (high != FromSigned(value).high)
        {
            throw std::overflow_error("PolygonChordMoments: twice area outside int64");
        }
        return value;
    }

    double ToDouble() const noexcept
    {
        const bool negative = (high >> 63) != 0;
        const auto magnitude = negative ? PolygonMomentInteger{} - *this : *this;
        const double result = std::ldexp(static_cast<double>(magnitude.high), 64) +
                              static_cast<double>(magnitude.low);
        return negative ? -result : result;
    }

private:
    static std::uint64_t Magnitude(std::int64_t value) noexcept
    {
        const auto bits = static_cast<std::uint64_t>(value);
        return value < 0 ? std::uint64_t{0} - bits : bits;
    }
};
}

class PolygonChordMoments
{
public:
    using Point = std::pair<std::int64_t, std::int64_t>;

    struct Result
    {
        std::int64_t signed_area2;
        std::optional<std::pair<double, double>> centroid;
    };

    struct Chord
    {
        std::size_t from, to;
        std::int64_t signed_area2;
    };

    explicit PolygonChordMoments(std::span<const Point> points)
        : state_(std::make_shared<const Storage>(points))
    {
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return state_ ? state_->points.size() : 0;
    }

    [[nodiscard]] Result total() const
    {
        return state_ ? Summarize(state_->prefix.back()) : Result{0, std::nullopt};
    }

    [[nodiscard]] Result slice(std::size_t from, std::size_t to) const
    {
        CheckSlice(from, to);
        const auto &prefix = state_->prefix;
        auto moments = prefix[to] - prefix[from];
        if (from > to)
        {
            moments = moments + prefix.back();
        }
        return Summarize(moments + EdgeMoments(state_->points[to], state_->points[from]));
    }

    [[nodiscard]] std::int64_t slice_area2(std::size_t from, std::size_t to) const
    {
        CheckSlice(from, to);
        const auto &prefix = state_->prefix;
        auto area = prefix[to].area - prefix[from].area;
        if (from > to)
        {
            area = area + prefix.back().area;
        }
        return (area + Integer::FromSigned(Cross(state_->points[to], state_->points[from]))).ToSigned();
    }

    // 頂点0の反対側にある頂点を1つ探す。外積が同じなら座標で順序を付ける。
    // 2つの鎖で内外が切り替わる辺を探し、残る頂点を入力順で a..b とする。
    // 両端の交点を補う三角形はすべて同じ向き。全体から引かずに足すと小面積も保てる。
    [[nodiscard]] long double cut_area(Point p, Point q) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (p == q)
        {
            throw std::invalid_argument("PolygonChordMoments: zero direction");
        }
        CheckCoordinate(p.first);
        CheckCoordinate(p.second);
        CheckCoordinate(q.first);
        CheckCoordinate(q.second);
#endif
        const auto n = size();
        if (n < 3)
        {
            return 0;
        }
        const auto &v = state_->points;
        const auto side = [&](std::size_t i) { return Orient(p, q, v[i]); };
        const auto inside = [&](std::size_t i) { return side(i) >= 0; };
        const bool keep = inside(0);
        auto opposite = n / 2;
        if (inside(opposite) == keep)
        {
            opposite = Extreme(n, [&](std::size_t i, std::size_t j)
            {
                const auto x = side(i), y = side(j);
                return x == y ? v[i] < v[j] : (keep ? x < y : x > y);
            });
            if (inside(opposite) == keep)
            {
                return keep ? std::abs(state_->prefix.back().area.ToSigned()) / 2.L : 0.L;
            }
        }
        const auto crossing = [&](std::size_t lo, std::size_t hi, bool initial)
        {
            while (hi - lo > 1)
            {
                const auto mid = lo + (hi - lo) / 2;
                if (inside(mid) == initial)
                {
                    lo = mid;
                }
                else
                {
                    hi = mid;
                }
            }
            return lo;
        };
        const auto first = crossing(0, opposite, keep);
        const auto last = crossing(opposite, n, !keep);
        const auto s = keep ? last : first;
        const auto b = keep ? first : last;
        const auto a = s + 1 == n ? 0 : s + 1;
        const auto t = b + 1 == n ? 0 : b + 1;
        const auto fa = side(a), fb = side(b), ft = side(t);
        const auto u = static_cast<long double>(fa) / (fa - side(s));
        const auto w = static_cast<long double>(fb) / (fb - ft);
        const auto complement = static_cast<long double>(-ft) / (fb - ft);
        const auto area = slice_area2(a, b) + w * Orient(v[a], v[b], v[t])
            + u * (complement * Orient(v[a], v[b], v[s]) + w * Orient(v[a], v[t], v[s]));
        return std::abs(area) / 2;
    }

    // 凸多角形から切り出す部分の面積の2倍は最大8×10^18。
    // 符号付き64ビットに収まるので下位64ビットだけで計算できる。
    // 最初の始点だけ二分探索し、目標を初めて超える終点の直前から走査する。
    // 終点を固定して始点を進めると面積は増えない。目標未満で通過した終点は戻さない。
    // 面積の2倍は整数。目標を最寄りの整数に丸め、同距離なら丸める前の目標側を選ぶ。
    // 全体に分子を直接掛けず、商と余りに分ける。余りと分子の積は2^62未満。
    [[nodiscard]] std::optional<Chord> closest_area_chord(std::int32_t numerator, std::int32_t denominator) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (denominator <= 0 || numerator < 0 || numerator > denominator)
        {
            throw std::invalid_argument("PolygonChordMoments: invalid area fraction");
        }
#endif
        const auto n = size();
        if (n < 4)
        {
            return std::nullopt;
        }
        const auto total = std::abs(state_->prefix.back().area.ToSigned());
        const auto area2 = [&](std::size_t from, std::size_t to)
        {
            const auto &prefix = state_->prefix;
            auto area = prefix[to].area.low - prefix[from].area.low;
            if (from > to)
            {
                area += prefix.back().area.low;
            }
            area += static_cast<std::uint64_t>(Cross(state_->points[to], state_->points[from]));
            return std::bit_cast<std::int64_t>(area);
        };
        const auto residue = total % denominator * numerator;
        const bool rounded_up = (residue % denominator) * 2 > denominator;
        const auto target = total / denominator * numerator + residue / denominator + rounded_up;
        Chord best{};
        auto distance = std::numeric_limits<std::int64_t>::max();
        std::size_t end = 2;
        if (n >= 256)
        {
            std::size_t lo = 2, hi = n - 2;
            while (lo < hi)
            {
                const auto middle = (lo + hi) / 2;
                const auto a = area2(0, middle);
                if (std::abs(a) == target)
                {
                    return Chord{0, middle, a};
                }
                if (std::abs(a) < target)
                {
                    lo = middle + 1;
                }
                else
                {
                    hi = middle;
                }
            }
            if (lo > 2)
            {
                end = lo - 1;
            }
        }
        for (std::size_t from = 0; from < n; ++from)
        {
            if (end < from + 2)
            {
                end = from + 2;
            }
            for (;; ++end)
            {
                const auto to = end < n ? end : end - n;
                const auto area = area2(from, to);
                const auto delta = std::abs(area) - target;
                if (delta == 0)
                {
                    return Chord{from, to, area};
                }
                const auto error = std::abs(delta);
                if (error < distance || (error == distance && (delta < 0) == rounded_up))
                {
                    distance = error;
                    best = {from, to, area};
                }
                if (delta > 0 || end == from + n - 2)
                {
                    break;
                }
            }
        }
        return best;
    }

private:
    using Integer = detail::PolygonMomentInteger;

    struct Moments
    {
        Integer area;
        Integer x;
        Integer y;

        Moments operator+(const Moments &other) const noexcept
        {
            return {area + other.area, x + other.x, y + other.y};
        }

        Moments operator-(const Moments &other) const noexcept
        {
            return {area - other.area, x - other.x, y - other.y};
        }
    };

    struct Storage
    {
        std::vector<Point> points;
        std::vector<Moments> prefix;

        explicit Storage(std::span<const Point> input) : points(input.begin(), input.end())
        {
            for (const auto &[x, y] : points)
            {
                CheckCoordinate(x);
                CheckCoordinate(y);
            }
            prefix.reserve(points.size() + 1);
            prefix.emplace_back();
            for (std::size_t to = 1; to < points.size(); ++to)
            {
                prefix.push_back(prefix.back() + EdgeMoments(points[to - 1], points[to]));
            }
            if (!points.empty())
            {
                prefix.push_back(prefix.back() + EdgeMoments(points.back(), points.front()));
            }
        }
    };

    std::shared_ptr<const Storage> state_;

    static void CheckCoordinate(std::int64_t value)
    {
        constexpr std::int64_t kLimit = 1000000000;
        if (value < -kLimit || value > kLimit)
        {
            throw std::out_of_range("PolygonChordMoments: coordinate magnitude");
        }
    }

    void CheckSlice([[maybe_unused]] std::size_t from, [[maybe_unused]] std::size_t to) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (from >= size() || to >= size())
        {
            throw std::out_of_range("PolygonChordMoments: vertex index");
        }
#endif
    }

    static std::int64_t Orient(const Point &a, const Point &b, const Point &c) noexcept
    {
        return (b.first - a.first) * (c.second - a.second) - (b.second - a.second) * (c.first - a.first);
    }

    // 頂点0から値が減る向きに進む。もう一度減り始める部分の値は頂点0より大きい。
    template <class Less>
    static std::size_t Extreme(std::size_t n, Less less)
    {
        const bool reverse = less(0, 1);
        if (reverse && less(0, n - 1))
        {
            return 0;
        }
        const auto index = [&](std::size_t i) { return reverse ? n - i : i; };
        std::size_t lo = 1, hi = n - 1;
        while (lo < hi)
        {
            const auto mid = lo + (hi - lo) / 2;
            const auto i = index(mid);
            if (less(i, 0) && less(index(mid + 1), i))
            {
                lo = mid + 1;
            }
            else
            {
                hi = mid;
            }
        }
        return index(lo);
    }

    static std::int64_t Cross(const Point &from, const Point &to) noexcept
    {
        return from.first * to.second - from.second * to.first;
    }

    static Moments EdgeMoments(const Point &from, const Point &to) noexcept
    {
        const auto cross = Cross(from, to);
        return {Integer::FromSigned(cross),
                Integer::Product(cross, from.first + to.first),
                Integer::Product(cross, from.second + to.second)};
    }

    static Result Summarize(const Moments &moments)
    {
        const auto area = moments.area.ToSigned();
        if (area == 0)
        {
            return {0, std::nullopt};
        }
        const double divisor = 3 * static_cast<double>(area);
        return {area, std::pair{moments.x.ToDouble() / divisor, moments.y.ToDouble() / divisor}};
    }
};
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
