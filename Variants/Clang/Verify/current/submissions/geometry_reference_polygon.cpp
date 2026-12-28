// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: ローカル独立検査

// Library: Geometry/Polygon.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Geometry/Polygon.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/geometry_point.md
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/geometry_orientation.md
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/geometry_area.md
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/geometry_point_location.md
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/convex_hull.md
//
// API一覧
// [geo::Epsilon]
// Epsilon{abs,rel}: 非負有限の絶対・相対許容幅（既定は各1e-12L）。
// tolerance(scale): abs + rel * abs(scale) を返す。O(1)。
//
// [geo::Point]
// Point<T,C=DefaultCalc<T>>{x,y}: 符号付き整数/浮動小数点の集成体。座標・座標演算はT、差・積・和はCに収まる有限入力。
// DefaultCalc<T>: 整数は対応環境で128ビット拡張、標準代替はint64_t。浮動小数点はT。
// PointI/PointD/PointLD/RealPoint: int64_t/double/long double/long doubleのPoint。Value/Calc/Realは座標/計算/距離の型。
// 比較は座標の完全一致・辞書順。単項-, +,-,*,+=,-=,*= は座標演算、点同士の * は内積、^ は外積。O(1)。
// dot/cross/norm2/dist2/orient は C、norm/dist は Real、ccw は符号を返す。dist2/orient の差は C で計算する。
// rotated90(k)/rot90(k) は反時計回り90度の k 倍のコピー/更新、arg は偏角。O(1)。
// 浮動小数点専用: /,/= は非零スカラー除算、rotated/rot はラジアン回転、normalized は非零点の単位化。
// almost_equal は成分別の誤差比較。cast<U,D>() は座標型変換。arg_cmp は零点を先頭に偏角・距離順。O(1)。
// 浮動 arg_cmp は丸めた偏角が等しければ距離順。ostream は (x,y) を出力する。O(1)。
//
// [geo::点の関数]
// 点の関数。座標は有限、整数の差・積は C に収まる入力を扱う。
// predicate_sign<T,C>(value,scale,eps): 整数は厳密、実数は許容幅で -1/0/1 を返す。O(1)。
// orientation(a,b,c,eps): 左折1、直進0、右折-1。整数では厳密。O(1)。
// to_real(p): long double 座標へ変換する。O(1)。
// distance(p,q): 2点間距離を Point::Real で返す。O(1)。
//
// [geo::Line / geo::Segment]
// Segment{a,b} は閉線分（零長可）、Line{a,b} は相異なる2点で表す直線。
//
// [geo::on_segment]
// on_segment(p,s,eps): 閉線分上（端点を含む）なら true。整数では厳密。O(1)。
//
// [geo::Location]
// Location: containsの戻り値。Outside/Boundary/Insideは外部/境界/内部。
//
// [多角形・三角形]
// 多角形は vector<Point<T,C>>。先頭点の重複による閉包は不要。
// signed_area2(poly): 符号付き面積の2倍を C で返す。反時計回りが正。O(N)、空は0。
// area(poly): 面積の絶対値を long double で返す。O(N)。
// signed_triangle_area2(a,b,c): 三角形の符号付き面積の2倍をCで返す。差・積・減算がCに収まる入力。O(1)。
// triangle_area(a,b,c): 三角形の面積をlong doubleで返す。退化三角形は0。配列確保なし。O(1)。
// perimeter(poly): 閉じた辺の総延長。0/1点は0、2点は往復分。O(N)。
// contains(poly,p,eps): 単純多角形の内外・境界を巻き数で返す。0点は外、1/2点は境界のみ。O(N)。
// convex_hull(points,eps): 完全一致を除き、辞書順最小点から反時計回りの凸包。一直線は両端のみ。
// 符号付き64ビット以下の整数座標は全域で正確に判定しO(N+1)、他はO((N+1)log(N+2))。
// convex_hull_sorted(points,eps): 辞書順整列済みのgeo::Pointから反時計回りの凸包を返す。重複可。O(N)。
// centroid(poly,eps): 単純多角形の面積重心。3点未満または面積0なら nullopt。O(N)。
// convex_cut(poly,l,eps): 凸多角形と有向非零長直線の左側（境界含む）との共通部分。O(N)。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <bit>
#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <ostream>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_GEO_EPSILON_DEFINED
#define SIRKIT_GEO_EPSILON_DEFINED
namespace geo {
struct Epsilon {
    long double abs = 1e-12L;
    long double rel = 1e-12L;
    constexpr long double tolerance(long double scale) const {
        if consteval {
            // 実行時のfabsに依存せず、負のゼロも正のゼロへ揃える。
            const long double magnitude = scale == 0 ? 0.0L : (scale < 0 ? -scale : scale);
            return abs + rel * magnitude;
        }
        return abs + rel * std::abs(scale);
    }
};
}
#endif

#ifndef SIRKIT_GEO_POINT_DEFINED
#define SIRKIT_GEO_POINT_DEFINED
namespace geo {
#if defined(__SIZEOF_INT128__) && !defined(GEO_DISABLE_INT128) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
template<class T> using DefaultCalc = std::conditional_t<std::is_integral_v<T>, __int128_t, T>;
#else
template<class T> using DefaultCalc = std::conditional_t<std::is_integral_v<T>, std::int64_t, T>;
#endif
template<class T, class C = DefaultCalc<T>>
struct Point {
    static_assert((std::is_integral_v<T> && std::is_signed_v<T>) || std::is_floating_point_v<T>);
    using Value = T;
    using Calc = C;
    using Real = std::conditional_t<std::is_floating_point_v<T>, T, long double>;
    T x = 0;
    T y = 0;
    constexpr bool operator==(const Point& p) const { return x == p.x && y == p.y; }
    constexpr bool operator!=(const Point& p) const { return !(*this == p); }
    constexpr bool operator<(const Point& p) const { return x < p.x || (x == p.x && y < p.y); }
    constexpr bool operator>(const Point& p) const { return p < *this; }
    constexpr bool operator<=(const Point& p) const { return !(p < *this); }
    constexpr bool operator>=(const Point& p) const { return !(*this < p); }
    constexpr Point operator+(const Point& p) const {
        return {T(C(x) + C(p.x)), T(C(y) + C(p.y))};
    }
    constexpr Point operator-(const Point& p) const {
        return {T(C(x) - C(p.x)), T(C(y) - C(p.y))};
    }
    constexpr Point operator-() const {
        return {T(-C(x)), T(-C(y))};
    }
    constexpr Point& operator+=(const Point& p) { return *this = *this + p; }
    constexpr Point& operator-=(const Point& p) { return *this = *this - p; }
    constexpr Point operator*(T k) const {
        return {T(C(x) * C(k)), T(C(y) * C(k))};
    }
    template<std::floating_point U> requires std::is_integral_v<T>
    Point operator*(U) const = delete;
    constexpr Point& operator*=(T k) { return *this = *this * k; }
    template<std::floating_point U> requires std::is_integral_v<T>
    Point& operator*=(U) = delete;
    friend constexpr Point operator*(T k, const Point& p) { return p * k; }
    template<std::floating_point U> requires std::is_integral_v<T>
    friend Point operator*(U, const Point&) = delete;
    Point operator/(T k) const requires std::is_floating_point_v<T> {
        if (k == 0) throw std::domain_error("zero divisor");
        return {T(C(x) / C(k)), T(C(y) / C(k))};
    }
    Point& operator/=(T k) requires std::is_floating_point_v<T> { return *this = *this / k; }
    constexpr C dot(const Point& p) const {
        return C(x) * C(p.x) + C(y) * C(p.y);
    }
    constexpr C cross(const Point& p) const {
        return C(x) * C(p.y) - C(y) * C(p.x);
    }
    constexpr C operator*(const Point& p) const { return dot(p); }
    constexpr C operator^(const Point& p) const { return cross(p); }
    constexpr C norm2() const { return dot(*this); }
    Real norm() const {
        return std::hypot(Real(x), Real(y));
    }
    constexpr C dist2(const Point& p) const {
        C dx = C(x) - C(p.x), dy = C(y) - C(p.y);
        return dx * dx + dy * dy;
    }
    // 各座標を丸めると近い2点が重なる場合は、両端の差も収まる符号なし型で先に引く。
    Real dist(const Point& p) const {
        if constexpr (std::is_integral_v<T> && std::numeric_limits<T>::digits > std::numeric_limits<Real>::digits) {
            using U = std::make_unsigned_t<T>;
            const auto diff = [](T a, T b) -> U {
                return U(std::max(a, b)) - U(std::min(a, b));
            };
            return std::hypot(Real(diff(x, p.x)), Real(diff(y, p.y)));
        }
        return std::hypot(Real(x) - Real(p.x), Real(y) - Real(p.y));
    }
    constexpr C orient(const Point& b, const Point& c) const {
        return (C(b.x) - C(x)) * (C(c.y) - C(y)) - (C(b.y) - C(y)) * (C(c.x) - C(x));
    }
    constexpr int ccw(const Point& b, const Point& c) const { C v = orient(b, c); return (v > 0) - (v < 0); }
    constexpr Point rotated90(int k = 1) const {
        k %= 4;
        if (k < 0) k += 4;
        if (k == 1) return {T(-C(y)), x};
        if (k == 2) return {T(-C(x)), T(-C(y))};
        if (k == 3) return {y, T(-C(x))};
        return *this;
    }
    constexpr void rot90(int k = 1) { *this = rotated90(k); }
    Real arg() const {
        return std::atan2(Real(y), Real(x));
    }
    Point rotated(T angle) const requires std::is_floating_point_v<T> {
        T c = std::cos(angle), s = std::sin(angle);
        return {T(C(x) * C(c) - C(y) * C(s)), T(C(x) * C(s) + C(y) * C(c))};
    }
    void rot(T angle) requires std::is_floating_point_v<T> { *this = rotated(angle); }
    Point normalized() const requires std::is_floating_point_v<T> {
#ifndef SKIP_RUNTIME_CHECKS
        if (!std::isfinite(x) || !std::isfinite(y)) throw std::domain_error("nonfinite vector");
#endif
        T m = std::max(std::abs(x), std::abs(y));
        if (m == 0) throw std::domain_error("normalize zero vector");
        T ax = x / m, ay = y / m, length = std::hypot(ax, ay);
        return {ax / length, ay / length};
    }
    bool almost_equal(const Point& p, Epsilon eps = {}) const requires std::is_floating_point_v<T> {
        return std::abs(static_cast<long double>(x) - p.x) <= eps.tolerance(std::max(std::abs(static_cast<long double>(x)), std::abs(static_cast<long double>(p.x))))
            && std::abs(static_cast<long double>(y) - p.y) <= eps.tolerance(std::max(std::abs(static_cast<long double>(y)), std::abs(static_cast<long double>(p.y))));
    }
    template<class U, class D = DefaultCalc<U>> constexpr Point<U, D> cast() const {
        return {static_cast<U>(x), static_cast<U>(y)};
    }
    static bool arg_cmp(const Point& a, const Point& b) {
        bool az = a.x == 0 && a.y == 0, bz = b.x == 0 && b.y == 0;
        if (az || bz) return az && !bz;
        bool ah = a.y < 0 || (a.y == 0 && a.x < 0), bh = b.y < 0 || (b.y == 0 && b.x < 0);
        if (ah != bh) return ah < bh;
        if constexpr (std::is_integral_v<T>) {
            C turn = C(a.x) * C(b.y) - C(a.y) * C(b.x);
            if (turn != 0) return turn > 0;
            return a.norm2() < b.norm2();
        } else {
            // 固定した偏角キーで比較し、近い角度の丸めでも推移律を保つ。
            Real aa = std::atan2(a.y, a.x), ab = std::atan2(b.y, b.x);
            if (aa < 0) aa += 2 * std::numbers::pi_v<Real>;
            if (ab < 0) ab += 2 * std::numbers::pi_v<Real>;
            if (aa != ab) return aa < ab;
            Real na = std::hypot(a.x, a.y), nb = std::hypot(b.x, b.y);
            if (na != nb) return na < nb;
            return std::max(std::abs(a.x), std::abs(a.y)) < std::max(std::abs(b.x), std::abs(b.y));
        }
    }
    friend std::ostream& operator<<(std::ostream& out, const Point& p) { return out << '(' << p.x << ',' << p.y << ')'; }
};
using PointI = Point<std::int64_t>;
using PointD = Point<double>;
using PointLD = Point<long double>;
using RealPoint = PointLD;
}
#endif

#ifndef SIRKIT_GEO_POINT_FUNCTIONS_DEFINED
#define SIRKIT_GEO_POINT_FUNCTIONS_DEFINED
namespace geo {

template<class T, class C> int predicate_sign(C value, C scale, Epsilon eps = {}) {
    if constexpr (std::is_integral_v<T>) return (value > 0) - (value < 0);
    else {
        long double tolerance = eps.tolerance(static_cast<long double>(scale));
        return (value > tolerance) - (value < -tolerance);
    }
}

template<class T, class C> int orientation(const Point<T, C>& a, const Point<T, C>& b, const Point<T, C>& c, Epsilon eps = {}) {
    C ux = C(b.x) - C(a.x), uy = C(b.y) - C(a.y), vx = C(c.x) - C(a.x), vy = C(c.y) - C(a.y);
    C p = ux * vy, q = uy * vx;
    if constexpr (std::is_integral_v<T>) return (p > q) - (p < q);
    else return predicate_sign<T, C>(p - q, std::abs(p) + std::abs(q), eps);
}

template<class T, class C> RealPoint to_real(const Point<T, C>& p) { return p.template cast<long double>(); }

template<class T, class C> typename Point<T, C>::Real distance(const Point<T, C>& p, const Point<T, C>& q) { return p.dist(q); }
}
#endif

#ifndef SIRKIT_GEO_LINEAR_TYPES_DEFINED
#define SIRKIT_GEO_LINEAR_TYPES_DEFINED
namespace geo {
template<class T, class C = DefaultCalc<T>> struct Segment { Point<T, C> a, b; };
template<class T, class C = DefaultCalc<T>> struct Line { Point<T, C> a, b; };
}
#endif

#ifndef SIRKIT_GEO_ON_SEGMENT_DEFINED
#define SIRKIT_GEO_ON_SEGMENT_DEFINED
namespace geo {
template<class T, class C> bool on_segment(const Point<T, C>& p, const Segment<T, C>& s, Epsilon eps = {}) {
    if (orientation(s.a, s.b, p, eps) != 0) return false;
    C x = (C(p.x) - C(s.a.x)) * (C(p.x) - C(s.b.x));
    C y = (C(p.y) - C(s.a.y)) * (C(p.y) - C(s.b.y));
    if constexpr (std::is_integral_v<T>) return x + y <= 0;
    else return predicate_sign<T, C>(x + y, std::abs(x) + std::abs(y), eps) <= 0;
}
}
#endif

#ifndef SIRKIT_GEO_LOCATION_DEFINED
#define SIRKIT_GEO_LOCATION_DEFINED
namespace geo {
enum class Location { Outside, Boundary, Inside };
}
#endif

#ifndef SIRKIT_GEO_POLYGON_DEFINED
#define SIRKIT_GEO_POLYGON_DEFINED
namespace geo {

template<class T, class C> C signed_area2(const std::vector<Point<T, C>>& poly) {
    if (poly.size() < 3) return C{0};
    const C origin_x = C(poly[0].x), origin_y = C(poly[0].y);
    // 直前の頂点の座標差を次の三角形にも使う。
    C previous_x = C(poly[1].x) - origin_x, previous_y = C(poly[1].y) - origin_y;
    C result = 0;
    const auto* it = poly.data() + 2;
    const auto* end = poly.data() + poly.size();
    for (; it != end; ++it) {
        const C x = C(it->x) - origin_x, y = C(it->y) - origin_y;
        result += previous_x * y - previous_y * x;
        previous_x = x; previous_y = y;
    }
    return result;
}

template<class T, class C> long double area(const std::vector<Point<T, C>>& poly) {
    return std::abs(static_cast<long double>(signed_area2(poly))) / 2;
}

template<class T, class C> long double perimeter(const std::vector<Point<T, C>>& poly) {
    if (poly.size() < 2) return 0;
    long double result = 0;
    for (std::size_t i = 0; i < poly.size(); ++i) result += poly[i].dist(poly[i + 1 == poly.size() ? 0 : i + 1]);
    return result;
}

template<class T, class C> Location contains(const std::vector<Point<T, C>>& poly, const Point<T, C>& p, Epsilon eps = {}) {
    if (poly.empty()) return Location::Outside;
    if (poly.size() == 1) return on_segment(p, Segment<T, C>{poly[0], poly[0]}, eps) ? Location::Boundary : Location::Outside;
    std::int64_t winding = 0;
    for (std::size_t i = 0; i < poly.size(); ++i) {
        const auto& a = poly[i];
        const auto& b = poly[i + 1 == poly.size() ? 0 : i + 1];
        if constexpr (std::is_integral_v<T>) {
            if ((a.y < p.y && b.y < p.y) || (a.y > p.y && b.y > p.y)) continue;
        }
        int side = orientation(a, b, p, eps);
        if (side == 0) {
            if constexpr (std::is_integral_v<T>) {
                // 上の走査で p.y が辺の y の範囲内と確認済み。
                if (std::min(a.x, b.x) <= p.x && p.x <= std::max(a.x, b.x)) return Location::Boundary;
            } else if (on_segment(p, Segment<T, C>{a, b}, eps)) return Location::Boundary;
        }
        if (a.y <= p.y && p.y < b.y && side > 0) ++winding;
        if (b.y <= p.y && p.y < a.y && side < 0) --winding;
    }
    return winding != 0 ? Location::Inside : Location::Outside;
}

}
#ifndef SIRKIT_GEO_CONVEX_HULL_IMPL_DEFINED
#define SIRKIT_GEO_CONVEX_HULL_IMPL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
// 四隅に点がある長方形の中心部は凸包の内部。標本は省くかどうかの判断だけに使う。
template<class T, class C>
void convex_hull_prune(std::vector<geo::Point<T, C>>& points, T min_x, T min_y,
                       std::uint64_t width, std::uint64_t height) {
    // 横幅が狭い場合は呼出側で横座標ごとの集計を選ぶ。
    if (points.size() < 4096 || height < 16) return;
    const auto dx = width >> 4, dy = height >> 4;
    const auto l = static_cast<T>(std::uint64_t(min_x) + dx);
    const auto r = static_cast<T>(std::uint64_t(min_x) + width - dx);
    const auto b = static_cast<T>(std::uint64_t(min_y) + dy);
    const auto t = static_cast<T>(std::uint64_t(min_y) + height - dy);
    unsigned corners = 0, inside = 0;
    const auto stride = points.size() / 1024;
    for (std::size_t i = 0; i < points.size(); i += stride) {
        const auto& p = points[i];
        const bool side_x = p.x <= l || p.x >= r;
        const bool side_y = p.y <= b || p.y >= t;
        inside += !side_x && !side_y;
        if (side_x && side_y) corners |= 1U << ((p.x >= r) + 2 * (p.y >= t));
    }
    if (corners != 15 || inside < 512) return;
    std::size_t size = 0;
    for (const auto p : points) {
        points[size] = p;
        size += (p.x <= l) | (p.x >= r) | (p.y <= b) | (p.y >= t);
    }
    points.resize(size);
}

// 横座標の等しい点からは、縦座標が最小と最大の2点だけが凸包に残り得る。
template<unsigned Bytes, class Key, class Offset>
void convex_hull_order_x(std::vector<Key>& keys, Offset offset) {
    std::array<std::array<std::size_t, 256>, Bytes> count{};
    for (const auto& key : keys) {
        const auto x = offset(key);
        for (unsigned i = 0; i < Bytes; ++i) ++count[i][(x >> (i * 8)) & 255];
    }
    std::vector<Key> tmp(keys.size());
    for (unsigned i = 0; i < Bytes; ++i) {
        auto& digit = count[i];
        if (digit[0] == keys.size()) continue;
        std::size_t sum = 0;
        for (auto& bucket : digit) {
            const auto next = sum + bucket;
            bucket = sum;
            sum = next;
        }
        for (const auto& key : keys) tmp[digit[(offset(key) >> (i * 8)) & 255]++] = key;
        keys.swap(tmp);
    }
}

template<class T, class C>
void convex_hull_reduce_x(std::vector<geo::Point<T, C>>& points, T min_x, T min_y,
                          int shift, std::uint64_t span, bool direct, bool packed) {
    using Point = geo::Point<T, C>;
    // 整列した列に対し、各 x の下端と上端を順に書き戻す。
    std::size_t size = 0;
    if (direct) {
        // 横幅が十分狭いときは、横座標ごとに下端と上端を直接集計する。
        std::vector<Point> bounds(span + 1, {std::numeric_limits<T>::max(), std::numeric_limits<T>::lowest()});
        for (const auto& p : points) {
            auto& b = bounds[(std::uint64_t(p.x) - std::uint64_t(min_x)) >> shift];
            b.x = std::min(b.x, p.y);
            b.y = std::max(b.y, p.y);
        }
        for (std::size_t i = 0; i < bounds.size(); ++i) {
            const auto [lo, hi] = bounds[i];
            const auto x = static_cast<T>(std::uint64_t(min_x) + (std::uint64_t(i) << shift));
            if (lo <= hi) points[size++] = {x, lo};
            if (lo < hi) points[size++] = {x, hi};
        }
    } else if (packed) {
        std::vector<std::uint64_t> keys(points.size());
        for (std::size_t i = 0; i < points.size(); ++i)
            keys[i] = ((std::uint64_t(points[i].x) - std::uint64_t(min_x)) << 32) |
                      (std::uint64_t(points[i].y) - std::uint64_t(min_y));
        convex_hull_order_x<4>(keys, [](std::uint64_t k) { return std::uint32_t(k >> 32); });
        for (std::size_t i = 0; i < keys.size();) {
            const auto off = keys[i] >> 32;
            auto lo = std::uint32_t(keys[i++]), hi = lo;
            while (i < keys.size() && (keys[i] >> 32) == off) {
                const auto y = std::uint32_t(keys[i++]);
                lo = std::min(lo, y);
                hi = std::max(hi, y);
            }
            const auto x = static_cast<T>(std::int64_t(min_x) + std::int64_t(off));
            points[size++] = {x, static_cast<T>(std::int64_t(min_y) + lo)};
            if (lo != hi) points[size++] = {x, static_cast<T>(std::int64_t(min_y) + hi)};
        }
    } else {
        convex_hull_order_x<8>(points, [=](const Point& p) { return std::uint64_t(p.x) - std::uint64_t(min_x); });
        for (std::size_t i = 0; i < points.size();) {
            const auto x = points[i].x;
            T lo = points[i++].y, hi = lo;
            while (i < points.size() && points[i].x == x) {
                const T y = points[i++].y;
                lo = std::min(lo, y);
                hi = std::max(hi, y);
            }
            points[size++] = {x, lo};
            if (lo != hi) points[size++] = {x, hi};
        }
    }
    points.resize(size);
}

// 64ビットの絶対差どうしの積を、上位・下位の順に比較できる形で返す。
inline auto convex_hull_product(std::uint64_t x, std::uint64_t y) {
#if defined(__SIZEOF_INT128__) && !defined(GEO_DISABLE_INT128) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
    return static_cast<__uint128_t>(x) * y;
#else
    const auto lo = std::uint64_t(std::uint32_t(x)) * std::uint32_t(y);
    const auto t = (x >> 32) * std::uint32_t(y) + (lo >> 32);
    const auto mid = std::uint32_t(x) * (y >> 32) + std::uint32_t(t);
    const auto hi = (x >> 32) * (y >> 32) + (t >> 32) + (mid >> 32);
    return std::pair{hi, (mid << 32) | std::uint32_t(lo)};
#endif
}

template<class T, class C>
bool convex_hull_wide_turn(const geo::Point<T, C>& a, const geo::Point<T, C>& b, const geo::Point<T, C>& c) {
    // 差も符号付き64ビットを超え得る。差の符号と絶対値から二つの積を比べる。
    const auto gap = [](T x, T y) { return std::uint64_t(std::max(x, y)) - std::uint64_t(std::min(x, y)); };
    const auto lhs = convex_hull_product(gap(b.x, a.x), gap(c.y, a.y));
    const auto rhs = convex_hull_product(gap(b.y, a.y), gap(c.x, a.x));
    const bool lneg = ((b.x < a.x) != (c.y < a.y)) && lhs != decltype(lhs){};
    const bool rneg = ((b.y < a.y) != (c.x < a.x)) && rhs != decltype(rhs){};
    return lneg != rneg ? rneg : lneg ? lhs < rhs : lhs > rhs;
}

template<std::size_t Capacity, class T, class C>
void convex_hull_pack(std::vector<geo::Point<T, C>>& points, T min_x, T min_y) {
    // 各軸の幅は32ビットに収まる。小さな列では2座標を1語に詰めて辞書順で整列する。
    std::array<std::uint64_t, Capacity> keys;
    std::size_t n = 0;
    for (const auto& p : points) {
        const auto dx = std::uint64_t(p.x) - std::uint64_t(min_x);
        const auto dy = std::uint64_t(p.y) - std::uint64_t(min_y);
        keys[n++] = (dx << 32) | dy;
    }
    if constexpr (Capacity <= 64) {
        std::sort(keys.begin(), keys.begin() + n);
    } else {
        // 次の値が1つ前に入るなら隣と交換し、さらに前に入るなら全体を整列する。
        for (std::size_t i = 1; i < n; ++i) {
            if (keys[i - 1] <= keys[i]) continue;
            if (i > 1 && keys[i - 2] > keys[i]) {
                std::sort(keys.begin(), keys.begin() + n);
                break;
            }
            std::swap(keys[i - 1], keys[i]);
        }
    }
    std::size_t count = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (i != 0 && keys[i] == keys[i - 1]) continue;
        points[count++] = {static_cast<T>(std::uint64_t(min_x) + (keys[i] >> 32)),
                           static_cast<T>(std::uint64_t(min_y) + std::uint32_t(keys[i]))};
    }
    points.resize(count);
}

inline std::size_t convex_hull_reserve_size(std::size_t points, std::size_t capacity) {
    if (points >= capacity) throw std::length_error("geometry hull capacity");
    return points + 1;
}

template<bool Sorted, class T, class C>
std::vector<geo::Point<T, C>> convex_hull_impl(std::vector<geo::Point<T, C>> points, geo::Epsilon eps) {
    constexpr bool fixed_integer = std::is_integral_v<T> && sizeof(T) <= 8;
    [[maybe_unused]] bool narrow = false;
    [[maybe_unused]] bool fits_calc = false;
    bool deduplicated = false;
    if constexpr (fixed_integer) {
        if (points.size() <= 1) return points;
        if constexpr (!Sorted) {
            if (points.size() == 2) {
                if (points[0] == points[1]) points.pop_back();
                else if (points[1] < points[0]) std::swap(points[0], points[1]);
                return points;
            }
        }
        T min_x = points.front().x, max_x = min_x;
        T min_y = points.front().y, max_y = min_y;
        [[maybe_unused]] std::uint64_t changing = 0;
        for (std::size_t i = 1; i < points.size(); ++i) {
            const auto& p = points[i];
            min_x = std::min(min_x, p.x); max_x = std::max(max_x, p.x);
            min_y = std::min(min_y, p.y); max_y = std::max(max_y, p.y);
#ifndef SKIP_RUNTIME_CHECKS
            if constexpr (Sorted) {
                if (p < points[i - 1]) throw std::invalid_argument("convex_hull_sorted: points are not sorted");
            }
#endif
            if constexpr (!Sorted) changing |= std::uint64_t(p.x) ^ std::uint64_t(points.front().x);
        }
        if (min_x == max_x || min_y == max_y) {
            if (min_x == max_x && min_y == max_y) return {{min_x, min_y}};
            return {{min_x, min_y}, {max_x, max_y}};
        }
        const auto span_x = std::uint64_t(max_x) - std::uint64_t(min_x);
        const auto span_y = std::uint64_t(max_y) - std::uint64_t(min_y);
        constexpr auto maximum = std::uint64_t(std::numeric_limits<std::int64_t>::max());
        // 積を別々に比較するため、外積の減算は行わない。
        narrow = span_x <= maximum && span_y <= maximum && span_x <= maximum / span_y;
        // 三角形の面積の2倍は外接長方形の面積以下。短辺が63ビットなら127ビットで足りる。
        if constexpr (std::numeric_limits<C>::is_integer && std::numeric_limits<C>::is_signed &&
                      std::numeric_limits<C>::digits >= 127)
            fits_calc = std::min(span_x, span_y) <= maximum;
        if constexpr (!Sorted) {
            // 狭義昇順なら重複もない。同一点か逆転が出たところからは整列だけを調べる。
            const auto start = std::adjacent_find(points.begin(), points.end(),
                [](const auto& p, const auto& q) { return !(p < q); });
            deduplicated = start == points.end();
            auto split = std::is_sorted_until(start, points.end());
            // 最初の逆転から3点以上が非増加なら反転し、両端で昇順が続くか調べる。
            if (points.end() - split >= 2 && !(*split < split[1])) {
                auto last = split + 2;
                while (last != points.end() && !(last[-1] < *last)) ++last;
                const auto first = split - 1;
                std::reverse(first, last);
                split = first != points.begin() && *first < first[-1]
                      ? first : std::is_sorted_until(last - 1, points.end());
            }
            if (split != points.end()) {
                const int shift = std::countr_zero(changing);
                const auto span = span_x >> shift;
                const bool direct = span <= std::min<std::size_t>(points.size() / 4, 65535);
                if (points.size() >= 16 && std::is_sorted(split, points.end())) {
                    // 整列済みの列が二つなら、線形時間で併合できる。
                    if (split + 1 == points.end()) {
                        const auto p = *split;
                        auto j = split;
                        while (j != points.begin() && p < j[-1]) {
                            *j = j[-1];
                            --j;
                        }
                        *j = p;
                    } else {
                        std::vector<geo::Point<T, C>> merged(points.size());
                        std::merge(points.begin(), split, split, points.end(), merged.begin());
                        points.swap(merged);
                    }
                } else if (points.size() >= 2048 || (points.size() >= 256 && direct)) {
                    if (!direct) convex_hull_prune(points, min_x, min_y, span_x, span_y);
                    constexpr auto u32 = std::numeric_limits<std::uint32_t>::max();
                    convex_hull_reduce_x(points, min_x, min_y, shift, span, direct, span_x <= u32 && span_y <= u32);
                    deduplicated = true;
                } else if (span_x <= UINT32_MAX && span_y <= UINT32_MAX) {
                    // ここには2048点未満の列だけが来る。64点以下では作業配列も小さくする。
                    if (points.size() <= 64) convex_hull_pack<64>(points, min_x, min_y);
                    else convex_hull_pack<2048>(points, min_x, min_y);
                    deduplicated = true;
                } else std::sort(points.begin(), points.end());
            }
        }
    } else if constexpr (!Sorted) std::sort(points.begin(), points.end());
    if (!deduplicated) points.erase(std::unique(points.begin(), points.end(), [](const auto& a, const auto& b) {
#ifndef SKIP_RUNTIME_CHECKS
        if constexpr (Sorted && !fixed_integer) {
            if (b < a) throw std::invalid_argument("convex_hull_sorted: points are not sorted");
        }
#endif
        return a == b;
    }), points.end());
    if (points.size() <= 1) {
        return points;
    }
    std::vector<geo::Point<T, C>> hull;
    const auto build = [&](auto left_turn) {
        hull.reserve(convex_hull_reserve_size(points.size(), hull.max_size()));
        for (const auto& p : points) {
            while (hull.size() >= 2 && !left_turn(hull[hull.size() - 2], hull.back(), p)) hull.pop_back();
            hull.push_back(p);
        }
        std::size_t lower = hull.size();
        for (std::size_t i = points.size() - 1; i-- > 0;) {
            while (hull.size() > lower && !left_turn(hull[hull.size() - 2], hull.back(), points[i])) hull.pop_back();
            hull.push_back(points[i]);
        }
        hull.pop_back();
    };
    using P = geo::Point<T, C>;
    if constexpr (fixed_integer) {
        if (narrow) {
            build([](const P& a, const P& b, const P& c) {
                const auto ux = std::int64_t(b.x) - std::int64_t(a.x), uy = std::int64_t(b.y) - std::int64_t(a.y);
                const auto vx = std::int64_t(c.x) - std::int64_t(a.x), vy = std::int64_t(c.y) - std::int64_t(a.y);
                return ux * vy > uy * vx;
            });
        } else if (fits_calc) {
            build([](const P& a, const P& b, const P& c) { return a.orient(b, c) > 0; });
        } else {
            build([](const P& a, const P& b, const P& c) { return convex_hull_wide_turn(a, b, c); });
        }
    } else if constexpr (std::is_integral_v<T>) {
        build([](const P& a, const P& b, const P& c) { return a.orient(b, c) > 0; });
    } else {
        build([&](const P& a, const P& b, const P& c) { return geo::orientation(a, b, c, eps) > 0; });
    }
    return hull;
}
}
#endif
namespace geo {
template<class T, class C> std::vector<Point<T, C>> convex_hull(std::vector<Point<T, C>> points, Epsilon eps = {}) {
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::convex_hull_impl<false>(std::move(points), eps);
}

}
#ifndef SIRKIT_CONVEX_HULL_SORTED_DEFINED
#define SIRKIT_CONVEX_HULL_SORTED_DEFINED
template<class T, class C>
std::vector<geo::Point<T, C>> convex_hull_sorted(std::vector<geo::Point<T, C>> points, geo::Epsilon eps = {}) {
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::convex_hull_impl<true>(std::move(points), eps);
}
#endif
namespace geo {

template<class T, class C> std::optional<RealPoint> centroid(const std::vector<Point<T, C>>& poly, Epsilon eps = {}) {
    if (poly.size() < 3) return std::nullopt;
    C total = 0;
    long double sx = 0, sy = 0;
    [[maybe_unused]] C scale = 0;
    for (std::size_t i = 2; i < poly.size(); ++i) {
        C weight = poly[0].orient(poly[i - 1], poly[i]);
        total += weight;
        if constexpr (!std::is_integral_v<T>) scale += std::abs(weight);
        long double ux = static_cast<long double>(C(poly[i - 1].x) - C(poly[0].x)), uy = static_cast<long double>(C(poly[i - 1].y) - C(poly[0].y));
        long double vx = static_cast<long double>(C(poly[i].x) - C(poly[0].x)), vy = static_cast<long double>(C(poly[i].y) - C(poly[0].y));
        sx += (ux + vx) * static_cast<long double>(weight);
        sy += (uy + vy) * static_cast<long double>(weight);
    }
    if (predicate_sign<T, C>(total, scale, eps) == 0) return std::nullopt;
    long double denominator = 3 * static_cast<long double>(total);
    return RealPoint{static_cast<long double>(poly[0].x) + sx / denominator, static_cast<long double>(poly[0].y) + sy / denominator};
}

template<class T, class C> std::vector<RealPoint> convex_cut(const std::vector<Point<T, C>>& poly, const Line<T, C>& line, Epsilon eps = {}) {
    if (line.a == line.b) throw std::domain_error("degenerate line");
    const auto n = poly.size();
    if (n == 0) return {};
    if (n == 1) {
        if (orientation(line.a, line.b, poly.front(), eps) < 0) return {};
        return {to_real(poly.front())};
    }
    std::vector<RealPoint> result;
    result.reserve(n + 1);
    const int first = orientation(line.a, line.b, poly.front(), eps);
    auto append = [&](const RealPoint& p) { if (result.empty() || result.back() != p) result.push_back(p); };
    int sa = first;
    const auto edges = (n > 2 ? n : 1);
    for (std::size_t i = 0; i < edges; ++i) {
        const auto& a = poly[i];
        const int sb = i + 1 == n ? first : orientation(line.a, line.b, poly[i + 1], eps);
        if (sa >= 0) append(to_real(a));
        if (sa * sb < 0) {
            const auto& b = poly[i + 1 == n ? 0 : i + 1];
            // 遠い端点から補間すると比が1に丸まり、交点が端点と重なることがある。
            const auto da = std::abs(static_cast<long double>(line.a.orient(line.b, a)));
            const auto db = std::abs(static_cast<long double>(line.a.orient(line.b, b)));
            const auto j = i + static_cast<std::size_t>(da > db);
            const auto& origin = poly[j == n ? 0 : j];
            const auto u = (da <= db ? da : -db) / (da + db);
            append({static_cast<long double>(origin.x) + u * static_cast<long double>(C(b.x) - C(a.x)),
                    static_cast<long double>(origin.y) + u * static_cast<long double>(C(b.y) - C(a.y))});
        }
        sa = sb;
    }
    if (n == 2 && sa >= 0) append(to_real(poly[1]));
    if (result.size() > 1 && result.front() == result.back()) result.pop_back();
    return result;
}
}
#ifndef SIRKIT_TRIANGLE_AREA_DEFINED
#define SIRKIT_TRIANGLE_AREA_DEFINED
template<class T, class C>
constexpr C signed_triangle_area2(const geo::Point<T, C>& a, const geo::Point<T, C>& b, const geo::Point<T, C>& c) {
    return a.orient(b, c);
}
template<class T, class C>
long double triangle_area(const geo::Point<T, C>& a, const geo::Point<T, C>& b, const geo::Point<T, C>& c) {
    return std::abs(static_cast<long double>(signed_triangle_area2(a, b, c))) / 2;
}
#endif
namespace geo {
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <string>
#include <utility>
#include <vector>

int main() {
    const ::sirkit::geo::PointI a{0, 0}, b{4, 0}, c{0, 3};
    assert(a.dist2(b) == 16 && a.orient(b, c) == 12);
    assert((b.rotated90() == ::sirkit::geo::PointI{0, 4}));
    assert(::sirkit::geo::orientation(a, b, c) == 1);
    const ::sirkit::geo::PointLD p{3, 4};
    assert(std::abs(p.normalized().norm() - 1) < 1e-12L);
#ifdef SIRKIT_GEO_LINEAR_DEFINED
    const ::sirkit::geo::Segment<std::int64_t> first{{0, 0}, {4, 0}}, overlap{{2, 0}, {6, 0}}, singleton{{1, 0}, {1, 0}};
    assert(::sirkit::geo::intersection(first, overlap).kind == ::sirkit::geo::SegmentIntersectionKind::Overlap);
    assert(::sirkit::geo::intersection(first, singleton).kind == ::sirkit::geo::SegmentIntersectionKind::Point);
    assert(::sirkit::geo::intersection(::sirkit::geo::Line<std::int64_t>{{0, 0}, {1, 0}}, ::sirkit::geo::Line<std::int64_t>{{0, 1}, {1, 1}}).kind == ::sirkit::geo::LineIntersectionKind::None);
    assert(std::abs(::sirkit::geo::distance(::sirkit::geo::PointI{1, 2}, singleton) - 2) < 1e-12L);
#endif
#ifdef SIRKIT_GEO_POLYGON_DEFINED
    const auto hull = ::sirkit::geo::convex_hull(std::vector<::sirkit::geo::PointI>{a, b, c, {1, 1}, a});
    assert(hull.size() == 3 && ::sirkit::geo::area(hull) == 6);
    assert(::sirkit::geo::contains(hull, ::sirkit::geo::PointI{1, 1}) == ::sirkit::geo::Location::Inside);
    assert(::sirkit::geo::contains(hull, a) == ::sirkit::geo::Location::Boundary);
    auto center = ::sirkit::geo::centroid(hull);
    assert(center && std::abs(center->x - 4.0L / 3) < 1e-12L && std::abs(center->y - 1) < 1e-12L);
    assert(!::sirkit::geo::centroid(std::vector<::sirkit::geo::PointI>{a, b}));
    assert(::sirkit::geo::convex_hull(std::vector<::sirkit::geo::PointI>{{0, 0}, {1, 0}, {2, 0}}).size() == 2);
#endif
#ifdef SIRKIT_GEO_CIRCLE_DEFINED
    const auto circle = ::sirkit::geo::circumcircle(a, b, c);
    assert(circle && std::abs(circle->radius - 2.5L) < 1e-12L);
    assert(!::sirkit::geo::circumcircle(a, a, b));
    const ::sirkit::geo::Circle unit{{0, 0}, 1};
    assert(::sirkit::geo::intersection(unit, ::sirkit::geo::Circle{{3, 0}, 1}).kind == ::sirkit::geo::CircleIntersectionKind::None);
    assert(::sirkit::geo::intersection(unit, unit).kind == ::sirkit::geo::CircleIntersectionKind::Coincident);
    assert(::sirkit::geo::intersection(unit, ::sirkit::geo::Circle{{2, 0}, 1}).kind == ::sirkit::geo::CircleIntersectionKind::Tangent);
    assert(::sirkit::geo::intersection(unit, ::sirkit::geo::Segment<long double>{{-2, 0}, {2, 0}}).size() == 2);
    assert(::sirkit::geo::intersection(unit, ::sirkit::geo::Segment<long double>{{2, 0}, {3, 0}}).empty());
#endif
    std::cout << "OK\n";
}
