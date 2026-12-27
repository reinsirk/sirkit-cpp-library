// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Geometry/Half_Plane_Intersection.cpp
// 参考（半平面による表現と辺の向き）: https://info.atcoder.jp/entry/algorithm_lectures/convex_polygon
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/half_plane_intersection.md
//
// API一覧
// HalfPlane{a,b,c}: ax+by<=c。|a|,|b|<=2*10^9、|c|<=2*10^18。
// half_plane_intersection(planes, lower, upper): 指定矩形内の共通部分。反時計回りの頂点(doubleの対)。
// 凸多角形でない共通部分も、線分は2点、点は1点、空は空列で返す。境界を含む。
// convex_polygon_intersection(a,b): 2つの凸多角形の共通部分を求める。入力は正の面積・反時計回り。
// 矩形の端点と入力頂点はpair<int64_t,int64_t>で、各座標の絶対値は10^9以下。
// 半平面h個はO((h+1)log(h+2))時間。凸多角形2個は合計n頂点でO(n+1)時間。
// いずれも領域は入力に対して線形。半平面の判定は整数で正確、返す座標は丸める。
// HalfPlaneIndex(planes={}): 同じ半平面列への格子点の照会を準備する。座標は各±10^9以内。
// contains({x,y}): 全制約を満たすか。y_range(x): 許される整数yの閉区間。空ならnullopt。
// 構築O((h+1)log(h+2))時間・O(h+1)領域、照会O(log(h+2))時間。コピーは独立、移動元は制約なし。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_HALF_PLANE_INTERSECTION_DEFINED
#define SIRKIT_HALF_PLANE_INTERSECTION_DEFINED

struct HalfPlane
{
    std::int64_t a;
    std::int64_t b;
    std::int64_t c;
};

namespace detail
{
using HalfPlaneVertex = std::pair<std::int64_t, std::int64_t>;
using HalfPlaneRealVertex = std::pair<double, double>;

struct HalfPlaneInteger
{
    std::uint64_t low = 0;
    std::uint64_t high = 0;

    HalfPlaneInteger operator+(const HalfPlaneInteger &other) const noexcept
    {
        const auto sum = low + other.low;
        return {sum, high + other.high + static_cast<unsigned>(sum < low)};
    }

    HalfPlaneInteger operator-(const HalfPlaneInteger &other) const noexcept
    {
        return {low - other.low, high - other.high - static_cast<unsigned>(low < other.low)};
    }

    static HalfPlaneInteger Product(std::int64_t a, std::int64_t b) noexcept
    {
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        const auto product = static_cast<__uint128_t>(static_cast<__int128_t>(a) * b);
        return {static_cast<std::uint64_t>(product), static_cast<std::uint64_t>(product >> 64)};
#else
        const auto x = Magnitude(a);
        const auto y = Magnitude(b);
        constexpr std::uint64_t kMask = 0xffffffff;
        const auto x0 = x & kMask, x1 = x >> 32;
        const auto y0 = y & kMask, y1 = y >> 32;
        const auto low_product = x0 * y0;
        const auto mixed_x = x1 * y0 + (low_product >> 32);
        const auto mixed_y = x0 * y1 + (mixed_x & kMask);
        const HalfPlaneInteger result{(mixed_y << 32) | (low_product & kMask),
                                      x1 * y1 + (mixed_x >> 32) + (mixed_y >> 32)};
        return (a < 0) == (b < 0) ? result : HalfPlaneInteger{} - result;
#endif
    }

    bool IsZero() const noexcept
    {
        return (low | high) == 0;
    }

    bool IsNegative() const noexcept
    {
        return (high >> 63) != 0;
    }

    long double ToReal() const noexcept
    {
        const auto magnitude = IsNegative() ? HalfPlaneInteger{} - *this : *this;
        const auto value = static_cast<long double>(magnitude.high) * 0x1p64L + magnitude.low;
        return IsNegative() ? -value : value;
    }

private:
    static std::uint64_t Magnitude(std::int64_t value) noexcept
    {
        const auto unsigned_value = static_cast<std::uint64_t>(value);
        return value < 0 ? std::uint64_t{0} - unsigned_value : unsigned_value;
    }
};

inline constexpr std::int64_t kHalfPlanePointLimit = 1000000000;
inline constexpr std::int64_t kHalfPlaneNormalLimit = 2 * kHalfPlanePointLimit;
inline constexpr std::int64_t kHalfPlaneOffsetLimit = kHalfPlaneNormalLimit * kHalfPlanePointLimit;

inline bool half_plane_within(std::int64_t value, std::int64_t limit) noexcept
{
    return -limit <= value && value <= limit;
}

inline void check_half_plane_vertex(const HalfPlaneVertex &point)
{
    if (!half_plane_within(point.first, kHalfPlanePointLimit) ||
        !half_plane_within(point.second, kHalfPlanePointLimit))
    {
        throw std::out_of_range("half_plane_intersection: coordinate magnitude");
    }
}

inline void check_half_plane_coefficients(const HalfPlane &line)
{
    if (!half_plane_within(line.a, kHalfPlaneNormalLimit) ||
        !half_plane_within(line.b, kHalfPlaneNormalLimit) ||
        !half_plane_within(line.c, kHalfPlaneOffsetLimit))
    {
        throw std::out_of_range("half_plane_intersection: coefficient magnitude");
    }
}

inline std::int64_t half_plane_cross(const HalfPlane &a, const HalfPlane &b) noexcept
{
    return a.a * b.b - a.b * b.a;
}

inline bool half_plane_first_half(const HalfPlane &line) noexcept
{
    return line.b > 0 || (line.b == 0 && line.a > 0);
}

inline std::int64_t half_plane_scale(const HalfPlane &line) noexcept
{
    return std::abs(line.a != 0 ? line.a : line.b);
}

inline bool half_plane_angle(const HalfPlane &a, const HalfPlane &b) noexcept
{
    const bool first_a = half_plane_first_half(a);
    const bool first_b = half_plane_first_half(b);
    if (first_a != first_b)
    {
        return first_a;
    }
    return half_plane_cross(a, b) > 0;
}

// 同じ向きでは原点からの符号付き距離が小さい制約を残す。
inline bool half_plane_tighter(const HalfPlane &a, const HalfPlane &b) noexcept
{
    const auto x = half_plane_scale(a), y = half_plane_scale(b);
    if (x == y)
    {
        return a.c < b.c;
    }
    return (HalfPlaneInteger::Product(a.c, y) - HalfPlaneInteger::Product(b.c, x)).IsNegative();
}

inline HalfPlaneInteger half_plane_side_at_vertex(const HalfPlane &a, const HalfPlane &b, const HalfPlane &query) noexcept
{
    // 交点を代入した値の分子。分母はcross(a,b)。
    return HalfPlaneInteger::Product(a.c, half_plane_cross(query, b)) +
           HalfPlaneInteger::Product(b.c, half_plane_cross(a, query)) -
           HalfPlaneInteger::Product(query.c, half_plane_cross(a, b));
}

inline bool half_plane_outside(const HalfPlane &a, const HalfPlane &b, const HalfPlane &test) noexcept
{
    const auto side = half_plane_side_at_vertex(a, b, test);
    return !side.IsZero() && (side.IsNegative() == (half_plane_cross(a, b) < 0));
}

inline HalfPlaneRealVertex half_plane_vertex(const HalfPlane &a, const HalfPlane &b) noexcept
{
    const auto x = HalfPlaneInteger::Product(a.c, b.b) - HalfPlaneInteger::Product(a.b, b.c);
    const auto y = HalfPlaneInteger::Product(a.a, b.c) - HalfPlaneInteger::Product(a.c, b.a);
    const auto determinant = half_plane_cross(a, b);
    return {static_cast<double>(x.ToReal() / determinant), static_cast<double>(y.ToReal() / determinant)};
}

// 法線の偏角順。同じ向きでは厳しい制約を残し、作業用の配列を両端キューに使う。
inline std::vector<HalfPlaneRealVertex> intersect_sorted_half_planes(std::vector<HalfPlane> lines)
{
    const auto same_direction = [](const auto &a, const auto &b)
    {
        return half_plane_first_half(a) == half_plane_first_half(b) &&
               half_plane_cross(a, b) == 0;
    };
    std::size_t used = 0;
    for (const auto &line : lines)
    {
        if (used != 0 && same_direction(lines[used - 1], line))
        {
            if (half_plane_tighter(line, lines[used - 1]))
            {
                lines[used - 1] = line;
            }
        }
        else
        {
            lines[used++] = line;
        }
    }
    lines.erase(lines.begin() + used, lines.end());

    std::size_t first = 0, last = 0;
    const auto drop_front = [&](const HalfPlane &limit, std::size_t minimum_size)
    {
        while (last - first >= minimum_size && half_plane_outside(lines[first], lines[first + 1], limit))
        {
            ++first;
        }
    };
    // 書き戻す場所は常に読み取り中の位置か、それより前にある。
    for (const auto line : lines)
    {
        while (last - first >= 2 && half_plane_outside(lines[last - 2], lines[last - 1], line))
        {
            --last;
        }
        drop_front(line, 2);
        if (first != last && half_plane_cross(lines[last - 1], line) == 0)
        {
            // 制約全体が有界なので、逆向きの法線が隣接したら共通部分は空。
            return {};
        }
        lines[last++] = line;
    }
    while (last - first >= 3 && half_plane_outside(lines[last - 2], lines[last - 1], lines[first]))
    {
        --last;
    }
    if (last - first >= 3)
    {
        drop_front(lines[last - 1], 3);
    }
    if (last - first < 3)
    {
        return {};
    }
    const auto active = std::span<const HalfPlane>(lines).subspan(first, last - first);

    std::vector<HalfPlaneRealVertex> result;
    result.reserve(active.size());
    for (std::size_t i = 0; i < active.size(); ++i)
    {
        const auto before = i == 0 ? active.size() - 1 : i - 1;
        const auto after = i + 1 == active.size() ? 0 : i + 1;
        if (half_plane_cross(active[i], active[after]) <= 0)
        {
            return {};
        }
        // 連続する交点が一致するとき、座標変換の前に重複を省く。
        if (!half_plane_side_at_vertex(active[before], active[i], active[after]).IsZero())
        {
            result.push_back(half_plane_vertex(active[i], active[after]));
        }
    }
    if (result.empty())
    {
        result.push_back(half_plane_vertex(active[0], active[1]));
    }
    return result;
}

// 右端の最下点から反時計回りに進むと、外向き法線は偏角0を起点とする昇順になる。
class PolygonHalfPlanes
{
    std::span<const HalfPlaneVertex> vertices_;
    std::size_t position_ = 0;
    std::size_t remaining_;
    std::int64_t left_, right_, bottom_, top_;

public:
    explicit PolygonHalfPlanes(std::span<const HalfPlaneVertex> vertices)
        : vertices_(vertices), remaining_(vertices.size())
    {
        left_ = right_ = vertices[0].first;
        bottom_ = top_ = vertices[0].second;
        auto right_bottom = vertices[0].second;
        for (std::size_t i = 0; i < vertices.size(); ++i)
        {
            const auto &p = vertices[i];
            check_half_plane_vertex(p);
            left_ = std::min(left_, p.first);
            bottom_ = std::min(bottom_, p.second);
            top_ = std::max(top_, p.second);
            if (p.first > right_ || (p.first == right_ && p.second < right_bottom))
            {
                right_ = p.first;
                right_bottom = p.second;
                position_ = i;
            }
        }
    }

    [[nodiscard]] bool strictly_before(const PolygonHalfPlanes &other) const
    {
        return right_ < other.left_ || top_ < other.bottom_;
    }

    // 初回は line を零で初期化し、以後は直前の値を渡す。
    bool next(HalfPlane &line)
    {
        while (remaining_ != 0)
        {
            --remaining_;
            const auto &a = vertices_[position_];
            position_ = position_ + 1 == vertices_.size() ? 0 : position_ + 1;
            const auto &b = vertices_[position_];
            const auto x = b.second - a.second, y = a.first - b.first;
            // 連続する平行な辺は同じ支持直線に載っている。
            if (a == b || (x * line.b == y * line.a && (line.a != 0 || line.b != 0)))
            {
                continue;
            }
            line = {x, y, a.first * b.second - a.second * b.first};
            return true;
        }
        return false;
    }
};
}

[[nodiscard]] inline std::vector<std::pair<double, double>> half_plane_intersection(
    std::span<const HalfPlane> constraints,
    std::pair<std::int64_t, std::int64_t> lower, std::pair<std::int64_t, std::int64_t> upper)
{
    detail::check_half_plane_vertex(lower);
    detail::check_half_plane_vertex(upper);
    if (lower.first > upper.first || lower.second > upper.second)
    {
        throw std::invalid_argument("half_plane_intersection: rectangle order");
    }
    std::vector<HalfPlane> lines{{1, 0, upper.first}, {0, 1, upper.second}, {-1, 0, -lower.first}, {0, -1, -lower.second}};
    lines.reserve(constraints.size() + lines.size());
    for (const auto &line : constraints)
    {
        detail::check_half_plane_coefficients(line);
        if (line.a != 0 || line.b != 0)
        {
            lines.push_back(line);
        }
        else if (line.c < 0)
        {
            return {};
        }
    }
    std::sort(lines.begin(), lines.end(), detail::half_plane_angle);
    return detail::intersect_sorted_half_planes(std::move(lines));
}

class HalfPlaneIndex
{
    using Int = std::int64_t;
    static constexpr Int kLimit = detail::kHalfPlanePointLimit;

    struct Line
    {
        std::int32_t a, b;
        Int c;

        [[nodiscard]] HalfPlane Expand() const noexcept
        {
            return {a, b, c};
        }
    };

    static Line Pack(const HalfPlane &p) noexcept
    {
        return {static_cast<std::int32_t>(p.a), static_cast<std::int32_t>(p.b), p.c};
    }

    // b>0 の直線にそろえ、(c-ax)/b の最小値を与える区間の左端を記録する。
    struct Piece
    {
        Line line;
        Int first;
    };

    struct Envelope
    {
        std::vector<Piece> pieces;

        static Int Switch(const HalfPlane &left, const HalfPlane &right)
        {
            const Int slope = detail::half_plane_cross(right, left);
            if (slope == 0)
            {
                return detail::half_plane_tighter(right, left) ? -kLimit : kLimit + 1;
            }
            // 右の式が左以下になる最初の整数。等号の処理も含め、丸め誤差を避ける。
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
            const auto offset = static_cast<__int128_t>(right.c) * left.b - static_cast<__int128_t>(left.c) * right.b;
            const auto x = offset / slope + (offset % slope > 0);
            return static_cast<Int>(std::clamp<__int128_t>(x, -kLimit, kLimit + 1));
#else
            using Wide = detail::HalfPlaneInteger;
            const auto offset = Wide::Product(right.c, left.b) - Wide::Product(left.c, right.b);
            Int lo = -kLimit, hi = kLimit + 1;
            while (lo < hi)
            {
                const Int mid = lo + (hi - lo) / 2;
                if ((Wide::Product(slope, mid) - offset).IsNegative())
                {
                    lo = mid + 1;
                }
                else
                {
                    hi = mid;
                }
            }
            return lo;
#endif
        }

        void Build()
        {
            const auto less = [](const Piece &a, const Piece &b) {
                return detail::half_plane_cross(a.line.Expand(), b.line.Expand()) < 0;
            };
            if (!std::is_sorted(pieces.begin(), pieces.end(), less))
            {
                std::sort(pieces.begin(), pieces.end(), less);
            }
            std::size_t used = 0;
            for (const auto &piece : pieces)
            {
                Int first = -kLimit;
                while (used != 0)
                {
                    const auto &last = pieces[used - 1];
                    first = Switch(last.line.Expand(), piece.line.Expand());
                    if (first > last.first)
                    {
                        break;
                    }
                    --used;
                }
                if (first <= kLimit)
                {
                    pieces[used++] = {piece.line, first};
                }
            }
            pieces.resize(used);
        }
    };

    struct Slab
    {
        Line upper, lower;
    };

    const Slab &At(Int x) const
    {
        static constexpr Slab empty{{0, 1, kLimit}, {0, 1, kLimit}};
        if (starts_.size() <= 1)
        {
            return slabs_.empty() ? empty : slabs_.front();
        }
        // x以下の最後の左端を探す。どちらへ進んでも残る候補は高々ceil(n/2)個。
        std::size_t base = 0;
        for (auto n = starts_.size(); n > 1; n -= n / 2)
        {
            const auto mid = base + n / 2;
            base = starts_[mid] <= static_cast<std::int32_t>(x) ? mid : base;
        }
        return slabs_[base];
    }

    static Int Floor(Int numerator, Int denominator)
    {
        return numerator / denominator - (numerator % denominator < 0);
    }

    Int left_ = -kLimit, right_ = kLimit;
    std::vector<std::int32_t> starts_;
    std::vector<Slab> slabs_;

public:
    explicit HalfPlaneIndex(std::span<const HalfPlane> planes = {})
    {
        std::size_t positive = 0, negative = 0;
        for (const auto &line : planes)
        {
            detail::check_half_plane_coefficients(line);
            // |y|<=kLimit より ax<=c+|b|*kLimit が必要。b=0の制約はここで処理し終える。
            const Int bound = line.c + std::abs(line.b) * kLimit;
            if (line.a > 0 && line.a * right_ > bound)
            {
                right_ = Floor(bound, line.a);
            }
            else if (line.a < 0 && line.a * left_ > bound)
            {
                left_ = -Floor(bound, -line.a);
            }
            else if (line.a == 0 && bound < 0)
            {
                right_ = -kLimit - 1;
            }
            if (left_ > right_)
            {
                return;
            }
            positive += line.b > 0;
            negative += line.b < 0;
        }
        if (positive + negative == 0)
        {
            return;
        }
        Envelope above, below;
        above.pieces.reserve(positive);
        below.pieces.reserve(negative);
        for (auto line : planes)
        {
            if (line.b > 0)
            {
                above.pieces.push_back({Pack(line), 0});
            }
            else if (line.b < 0)
            {
                line.b = -line.b;
                below.pieces.push_back({Pack(line), 0});
            }
        }
        above.Build();
        below.Build();
        const auto &upper = above.pieces, &lower = below.pieces;
        // 上限と下限が切り替わるxを併合し、1回の二分探索で両方を引けるようにする。
        std::size_t common = 0;
        while (common < upper.size() && common < lower.size() && upper[common].first == lower[common].first)
        {
            ++common;
        }
        starts_.reserve(upper.size() + lower.size() - common);
        slabs_.reserve(upper.size() + lower.size() - common);
        Line up{0, 1, kLimit}, down{0, 1, kLimit};
        std::size_t i = 0, j = 0;
        while (i < upper.size() || j < lower.size())
        {
            const Int next = std::min(i < upper.size() ? upper[i].first : kLimit + 1,
                                      j < lower.size() ? lower[j].first : kLimit + 1);
            if (i < upper.size() && upper[i].first == next)
            {
                up = upper[i++].line;
            }
            if (j < lower.size() && lower[j].first == next)
            {
                down = lower[j++].line;
            }
            starts_.push_back(static_cast<std::int32_t>(next));
            slabs_.push_back({up, down});
        }
    }

    HalfPlaneIndex(const HalfPlaneIndex &) = default;
    HalfPlaneIndex(HalfPlaneIndex &&other) noexcept
        : left_(std::exchange(other.left_, -kLimit)), right_(std::exchange(other.right_, kLimit)),
          starts_(std::move(other.starts_)), slabs_(std::move(other.slabs_))
    {
    }
    HalfPlaneIndex &operator=(HalfPlaneIndex other) noexcept
    {
        std::swap(left_, other.left_);
        std::swap(right_, other.right_);
        starts_.swap(other.starts_);
        slabs_.swap(other.slabs_);
        return *this;
    }

    [[nodiscard]] bool contains(std::pair<Int, Int> point) const
    {
        detail::check_half_plane_vertex(point);
        const auto [x, y] = point;
        if (x < left_ || right_ < x)
        {
            return false;
        }
        const auto &[up, down] = At(x);
        // どちらも64ビットに収まるので、上下を独立に評価する。
        return (Int(up.a) * x + Int(up.b) * y <= up.c) & (Int(down.a) * x - Int(down.b) * y <= down.c);
    }

    [[nodiscard]] std::optional<std::pair<Int, Int>> y_range(Int x) const
    {
        detail::check_half_plane_vertex({x, 0});
        if (x < left_ || right_ < x)
        {
            return std::nullopt;
        }
        const auto &[up, down] = At(x);
        const Int lo = std::max(-kLimit, -Floor(down.c - Int(down.a) * x, down.b));
        const Int hi = std::min(kLimit, Floor(up.c - Int(up.a) * x, up.b));
        if (lo > hi)
        {
            return std::nullopt;
        }
        return std::pair{lo, hi};
    }
};

[[nodiscard]] inline std::vector<std::pair<double, double>> convex_polygon_intersection(
    std::span<const std::pair<std::int64_t, std::int64_t>> a, std::span<const std::pair<std::int64_t, std::int64_t>> b)
{
    if (a.size() < 3 || b.size() < 3)
    {
        return {};
    }
    detail::PolygonHalfPlanes first(a), second(b);
    if (first.strictly_before(second) || second.strictly_before(first))
    {
        return {};
    }
    std::vector<HalfPlane> lines;
    lines.reserve(a.size() + b.size());
    HalfPlane left{}, right{};
    bool has_left = first.next(left), has_right = second.next(right);
    while (has_left || has_right)
    {
        if (!has_right || (has_left && detail::half_plane_angle(left, right)))
        {
            lines.push_back(left);
            has_left = first.next(left);
        }
        else
        {
            lines.push_back(right);
            has_right = second.next(right);
        }
    }
    return detail::intersect_sorted_half_planes(std::move(lines));
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
