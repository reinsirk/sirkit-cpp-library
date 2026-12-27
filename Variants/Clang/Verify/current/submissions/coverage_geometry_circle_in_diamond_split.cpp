#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://yukicoder.me/problems/no/172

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


// Library: Geometry/Line_Segment.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Geometry/Line_Segment.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/geometry_point.md
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/geometry_orientation.md
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/geometry_segment_intersection.md
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/geometry_point_segment_distance.md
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
// [geo::intersects]
// intersects(s,t,eps): 閉線分同士が端点・重なりを含め交わるか。O(1)。
//
// [geo::直線・線分の交差型]
// LineIntersectionKind: None/Point/Coincident。LineIntersection{kind,point}: 交点をoptional<RealPoint>で所有。
// SegmentIntersectionKind: None/Point/Overlap。SegmentIntersection{kind,points}: 近似交点、重なりは辞書順の両端点を所有。
//
// [geo::直線・線分の関数]
// 点・直線・閉線分の関数。交点・射影・距離は long double で近似する。
// projection(p,l): 非零長の直線 l 上への射影。O(1)。
// reflection(p,l): 直線 l に関して対称な点。projection と同じ前提。O(1)。
// closest_point(p,s): 閉線分上の最近点。零長線分は a を返す。O(1)。
// distance(p,l): 点と非零長直線の距離。O(1)。
// distance(p,s): 点と閉線分の距離（零長可）。O(1)。
// distance(s,t,eps): 閉線分間距離。intersects が真なら0。O(1)。
// intersection(l,m,eps): 非零長直線の交差種別と近似交点。O(1)。
// intersection(s,t,eps): 閉線分の交点、または元の座標で辞書順に選んだ重なりの両端点。O(1)。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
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

#ifndef SIRKIT_GEO_SEGMENT_FLOAT_DEFINED
#define SIRKIT_GEO_SEGMENT_FLOAT_DEFINED
namespace detail {

template<class C>
inline constexpr bool kExactFloatingSegment =
    std::is_floating_point_v<C> && std::numeric_limits<C>::radix == 2;

struct SegmentScaledMagnitude {
    long double fraction = 0;
    int exponent = 0;
    int sign = 0;
};

// 二進浮動小数点の積和を、共通の二進桁に揃えて加減算する。
template<class C>
class SegmentDeterminant {
    static constexpr int kFirstBit = 2 * (std::numeric_limits<C>::min_exponent - std::numeric_limits<C>::digits)
                                   - std::numeric_limits<long double>::digits - 64;
    static constexpr int kWords = (2 * std::numeric_limits<C>::max_exponent + 8 - kFirstBit + 31) / 32;
    using Words = std::array<std::uint32_t, kWords>;
    Words positive_{}, negative_{};
    int first_ = kWords;
    int last_ = -1;

    void accumulate(Words& words, long double value, int scale) {
        int exponent;
        long double fraction = std::frexp(value, &exponent);
        for (int bit = exponent + scale - kFirstBit - 32; fraction != 0; bit -= 32) {
            fraction = std::ldexp(fraction, 32);
            const auto chunk = static_cast<std::uint32_t>(fraction);
            fraction -= chunk;
            if (chunk == 0) continue;
            int word = bit / 32;
            first_ = std::min(first_, word);
            std::uint64_t carry = std::uint64_t{chunk} << (bit % 32);
            do {
                const auto sum = std::uint64_t{words[word]} + static_cast<std::uint32_t>(carry);
                words[word] = static_cast<std::uint32_t>(sum);
                carry = (carry >> 32) + (sum >> 32);
                last_ = std::max(last_, word++);
            } while (carry != 0);
        }
    }

    void add_product(C x, C y, bool subtract) {
        if (x == 0 || y == 0) return;
        int x_scale, y_scale;
        const long double a = std::frexp(static_cast<long double>(x), &x_scale);
        const long double b = std::frexp(static_cast<long double>(y), &y_scale);
        const long double high = a * b;
        // 仮数同士の積は通常範囲にあり、FMAで丸め前の残差を取り出せる。
        const long double low = std::fma(a, b, -high);
        const auto add_term = [&](long double term) {
            auto& words = (term < 0) != subtract ? negative_ : positive_;
            accumulate(words, std::abs(term), x_scale + y_scale);
        };
        add_term(high);
        add_term(low);
    }

    SegmentScaledMagnitude value(long double tolerance) {
        int top = last_;
        while (top >= first_ && positive_[top] == negative_[top]) --top;
        if (top < first_) return {};
        const bool negative = positive_[top] < negative_[top];
        auto& magnitude = negative ? negative_ : positive_;
        auto& other = negative ? positive_ : negative_;
        std::uint64_t borrow = 0;
        for (int i = first_; i <= top; ++i) {
            const std::uint64_t minuend = magnitude[i];
            const std::uint64_t subtrahend = std::uint64_t{other[i]} + borrow;
            magnitude[i] = static_cast<std::uint32_t>(minuend - subtrahend);
            borrow = minuend < subtrahend;
        }
        while (magnitude[top] == 0) --top;
        if (tolerance > 0) {
            if (!std::isfinite(tolerance)) return {};
            int exponent;
            std::frexp(tolerance, &exponent);
            int top_exponent;
            std::frexp(static_cast<long double>(magnitude[top]), &top_exponent);
            const int magnitude_exponent = kFirstBit + top * 32 + top_exponent;
            if (magnitude_exponent < exponent) return {};
            if (magnitude_exponent == exponent) {
                other.fill(0);
                accumulate(other, tolerance, 0);
                int i = top;
                while (i >= first_ && magnitude[i] == other[i]) --i;
                if (i < first_ || magnitude[i] < other[i]) return {};
            }
        }
        // 座標を近似する際は先頭の仮数だけを使用し、指数は別に保持する。
        constexpr int kLeadingWords = (std::numeric_limits<long double>::digits + 31) / 32;
        const int bottom = std::max(first_, top - kLeadingWords);
        long double leading = magnitude[top];
        for (int i = top - 1; i >= bottom; --i) leading = std::ldexp(leading, 32) + magnitude[i];
        int exponent;
        const long double fraction = std::frexp(leading, &exponent);
        return {fraction, exponent + kFirstBit + bottom * 32, negative ? -1 : 1};
    }

public:
    template<class T>
    SegmentScaledMagnitude orientation(const geo::Point<T, C>& a, const geo::Point<T, C>& b,
                                       const geo::Point<T, C>& c, long double tolerance = 0) {
        const C ax = C(a.x), ay = C(a.y), bx = C(b.x), by = C(b.y), cx = C(c.x), cy = C(c.y);
        add_product(bx, cy, false);
        add_product(bx, ay, true);
        add_product(ax, cy, true);
        add_product(by, cx, true);
        add_product(by, ax, false);
        add_product(ay, cx, false);
        return value(tolerance);
    }
};

template<class T, class C>
int floating_segment_side(const geo::Point<T, C>& a, const geo::Point<T, C>& b,
                          const geo::Point<T, C>& c, geo::Epsilon eps) {
    const C p = (C(b.x) - C(a.x)) * (C(c.y) - C(a.y));
    const C q = (C(b.y) - C(a.y)) * (C(c.x) - C(a.x));
    const long double determinant = static_cast<long double>(p) - static_cast<long double>(q);
    const long double scale = std::abs(static_cast<long double>(p)) + std::abs(static_cast<long double>(q));
    const long double tolerance = std::is_integral_v<T> ? 0 : eps.rel == 0 ? eps.abs : eps.tolerance(scale);
    // 差と積の丸め、非正規数の絶対誤差を含む保守的な幅。
    const long double error = 16 * std::numeric_limits<C>::epsilon() * scale
                            + 8 * static_cast<long double>(std::numeric_limits<C>::min());
    if (std::abs(std::abs(determinant) - tolerance) > error)
        return (determinant > tolerance) - (determinant < -tolerance);
    return SegmentDeterminant<C>{}.orientation(a, b, c, tolerance).sign;
}

template<class T, class C>
std::array<int, 4> floating_segment_sides(const geo::Segment<T, C>& s, const geo::Segment<T, C>& t,
                                         geo::Epsilon eps) {
    return {floating_segment_side(t.a, t.b, s.a, eps), floating_segment_side(t.a, t.b, s.b, eps),
            floating_segment_side(s.a, s.b, t.a, eps), floating_segment_side(s.a, s.b, t.b, eps)};
}

inline bool segment_proper_crossing(const std::array<int, 4>& sides) {
    return sides[0] * sides[1] < 0 && sides[2] * sides[3] < 0;
}

template<class T, class C>
bool floating_segment_endpoint(const geo::Point<T, C>& p, const geo::Segment<T, C>& s, int side,
                               geo::Epsilon eps) {
    if (side != 0) return false;
    if (std::is_integral_v<T> || (eps.abs == 0 && eps.rel == 0)) {
        return std::min(s.a.x, s.b.x) <= p.x && p.x <= std::max(s.a.x, s.b.x) &&
               std::min(s.a.y, s.b.y) <= p.y && p.y <= std::max(s.a.y, s.b.y);
    }
    const C x = (C(p.x) - C(s.a.x)) * (C(p.x) - C(s.b.x));
    const C y = (C(p.y) - C(s.a.y)) * (C(p.y) - C(s.b.y));
    return geo::predicate_sign<T, C>(x + y, std::abs(x) + std::abs(y), eps) <= 0;
}

template<class T, class C>
std::array<bool, 4> floating_segment_contacts(const geo::Segment<T, C>& s, const geo::Segment<T, C>& t,
                                             const std::array<int, 4>& sides, geo::Epsilon eps) {
    return {floating_segment_endpoint(s.a, t, sides[0], eps), floating_segment_endpoint(s.b, t, sides[1], eps),
            floating_segment_endpoint(t.a, s, sides[2], eps), floating_segment_endpoint(t.b, s, sides[3], eps)};
}

template<class T, class C>
SegmentScaledMagnitude floating_segment_magnitude(const geo::Point<T, C>& a, const geo::Point<T, C>& b,
                                                   const geo::Point<T, C>& c) {
    const auto convert = [](T value) { return static_cast<long double>(C(value)); };
    const long double ux = convert(b.x) - convert(a.x), uy = convert(b.y) - convert(a.y);
    const long double vx = convert(c.x) - convert(a.x), vy = convert(c.y) - convert(a.y);
    const long double p = ux * vy, q = uy * vx;
    const long double magnitude = std::abs(p - q);
    const long double scale = std::abs(p) + std::abs(q);
    // 交点の比に使う仮数は、桁落ちが小さい場合だけ通常演算から得る。
    if (magnitude > scale * 0x1p-12L && scale >= std::numeric_limits<long double>::min()) {
        int exponent;
        const long double fraction = std::frexp(magnitude, &exponent);
        return {fraction, exponent, 1};
    }
    return SegmentDeterminant<C>{}.orientation(a, b, c);
}

template<class T, class C>
geo::RealPoint floating_segment_crossing(const geo::Segment<T, C>& s, const geo::Segment<T, C>& t) {
    const auto a = floating_segment_magnitude(t.a, t.b, s.a);
    const auto b = floating_segment_magnitude(t.a, t.b, s.b);
    // 端点の向きが異符号なので、媒介変数の分母は絶対値の和になる。
    const bool reverse = a.exponent > b.exponent || (a.exponent == b.exponent && a.fraction > b.fraction);
    const auto& near = reverse ? b : a;
    const auto& far = reverse ? a : b;
    const long double scaled_near = std::ldexp(near.fraction, near.exponent - far.exponent);
    const long double ratio = scaled_near / (far.fraction + scaled_near);
    const auto& start = reverse ? s.b : s.a;
    const auto& end = reverse ? s.a : s.b;
    return {std::lerp(static_cast<long double>(C(start.x)), static_cast<long double>(C(end.x)), ratio),
            std::lerp(static_cast<long double>(C(start.y)), static_cast<long double>(C(end.y)), ratio)};
}

}
#endif

#ifndef SIRKIT_GEO_SEGMENT_PREDICATES_DEFINED
#define SIRKIT_GEO_SEGMENT_PREDICATES_DEFINED
namespace geo {
template<class T, class C> bool intersects(const Segment<T, C>& s, const Segment<T, C>& t, Epsilon eps = {}) {
    if constexpr (::sirkit::detail::kExactFloatingSegment<C>) {
        const auto sides = ::sirkit::detail::floating_segment_sides(s, t, eps);
        if (::sirkit::detail::segment_proper_crossing(sides)) return true;
        const auto contacts = ::sirkit::detail::floating_segment_contacts(s, t, sides, eps);
        return std::ranges::any_of(contacts, [](bool contact) { return contact; });
    } else if constexpr (std::is_integral_v<T>) {
        const int a = orientation(s.a, s.b, t.a, eps), b = orientation(s.a, s.b, t.b, eps);
        if (a * b > 0) return false;
        // 整数計算で共線と分かった場合は、変化する1軸だけを調べる。
        auto in_box = [](const Point<T, C>& p, const Segment<T, C>& line) {
            if constexpr (std::numeric_limits<C>::is_integer) {
                if (line.a.x != line.b.x)
                    return std::min(line.a.x, line.b.x) <= p.x && p.x <= std::max(line.a.x, line.b.x);
                if (line.a.y != line.b.y)
                    return std::min(line.a.y, line.b.y) <= p.y && p.y <= std::max(line.a.y, line.b.y);
                return p == line.a;
            }
            return std::min(line.a.x, line.b.x) <= p.x && p.x <= std::max(line.a.x, line.b.x) &&
                   std::min(line.a.y, line.b.y) <= p.y && p.y <= std::max(line.a.y, line.b.y);
        };
        if (a == 0) {
            if (b != 0) return in_box(t.a, s);
            if (s.a == s.b) return orientation(t.a, t.b, s.a, eps) == 0 && in_box(s.a, t);
            if constexpr (std::numeric_limits<C>::is_integer) {
                if (s.a.x != s.b.x)
                    return std::max(s.a.x, s.b.x) >= std::min(t.a.x, t.b.x) &&
                           std::max(t.a.x, t.b.x) >= std::min(s.a.x, s.b.x);
                return std::max(s.a.y, s.b.y) >= std::min(t.a.y, t.b.y) &&
                       std::max(t.a.y, t.b.y) >= std::min(s.a.y, s.b.y);
            }
            return std::max(s.a.x, s.b.x) >= std::min(t.a.x, t.b.x) &&
                   std::max(t.a.x, t.b.x) >= std::min(s.a.x, s.b.x) &&
                   std::max(s.a.y, s.b.y) >= std::min(t.a.y, t.b.y) &&
                   std::max(t.a.y, t.b.y) >= std::min(s.a.y, s.b.y);
        }
        if (b == 0) return in_box(t.b, s);
        const int c = orientation(t.a, t.b, s.a, eps), d = orientation(t.a, t.b, s.b, eps);
        return c * d <= 0;
    } else {
        const int a = orientation(s.a, s.b, t.a, eps), b = orientation(s.a, s.b, t.b, eps);
        const int c = orientation(t.a, t.b, s.a, eps), d = orientation(t.a, t.b, s.b, eps);
        if (a == 0 && on_segment(t.a, s, eps)) return true;
        if (b == 0 && on_segment(t.b, s, eps)) return true;
        if (c == 0 && on_segment(s.a, t, eps)) return true;
        if (d == 0 && on_segment(s.b, t, eps)) return true;
        return a * b < 0 && c * d < 0;
    }
}
}
#endif

#ifndef SIRKIT_GEO_LINEAR_RESULTS_DEFINED
#define SIRKIT_GEO_LINEAR_RESULTS_DEFINED
namespace geo {
enum class LineIntersectionKind { None, Point, Coincident };
enum class SegmentIntersectionKind { None, Point, Overlap };
struct LineIntersection { LineIntersectionKind kind = LineIntersectionKind::None; std::optional<RealPoint> point; };
struct SegmentIntersection { SegmentIntersectionKind kind = SegmentIntersectionKind::None; std::vector<RealPoint> points; };
}
#endif

#ifndef SIRKIT_GEO_LINEAR_DEFINED
#define SIRKIT_GEO_LINEAR_DEFINED
namespace detail {
// long doubleに変換すると近い点が重なる座標型は、符号なし型で差を先に求める。
template<class T, class C>
geo::RealPoint real_difference(const geo::Point<T, C>& a, const geo::Point<T, C>& b) {
    if constexpr (std::is_integral_v<T> && std::numeric_limits<T>::digits > std::numeric_limits<long double>::digits) {
        using U = std::make_unsigned_t<T>;
        const auto diff = [](T x, T y) {
            return x >= y ? static_cast<long double>(U(x) - U(y)) : -static_cast<long double>(U(y) - U(x));
        };
        return {diff(a.x, b.x), diff(a.y, b.y)};
    } else return geo::to_real(a) - geo::to_real(b);
}

// 整数座標の差の二乗和がlong doubleの指数範囲に収まるときは直接平方根を使える。
template<class T> inline constexpr bool direct_geo_length =
    std::is_integral_v<T> && std::numeric_limits<long double>::max_exponent > 2 * (std::numeric_limits<T>::digits + 1) + 1;

template<class T> long double real_length(geo::RealPoint d) {
    if constexpr (direct_geo_length<T>) return std::sqrt(d.norm2());
    else return d.norm();
}
template<class T> geo::RealPoint real_direction(geo::RealPoint d) {
    if constexpr (direct_geo_length<T>) {
        const auto length = real_length<T>(d);
        return {d.x / length, d.y / length};
    } else return d.normalized();
}

// Uの半分ずつに分けて乗算し、2桁の積を上位、下位の順に返す。
template<class U> std::pair<U, U> linear_product(U x, U y) {
    constexpr int half = std::numeric_limits<U>::digits / 2;
    constexpr U mask = (U(1) << half) - 1;
    const U a = x >> half, b = x & mask, c = y >> half, d = y & mask;
    const U r = b * c + ((b * d) >> half);
    const U t = a * d + (r & mask);
    return {a * c + (r >> half) + (t >> half), x * y};
}

// 差が積に比べて小さいときは両積の符号が同じ。絶対値の大きい積から小さい積を引く。
template<class U, class T, class C>
long double linear_product_difference(const geo::Point<T, C>& p, const geo::Point<T, C>& a,
                                      const geo::Point<T, C>& b) {
    const auto delta = [](T x, T y) { return x < y ? U(y) - U(x) : U(x) - U(y); };
    auto xy = linear_product(delta(p.x, a.x), delta(b.y, a.y));
    auto yx = linear_product(delta(p.y, a.y), delta(b.x, a.x));
    if (xy < yx) std::swap(xy, yx);
    const U low = xy.second - yx.second;
    const U high = xy.first - yx.first - (xy.second < yx.second);
    return std::ldexp(static_cast<long double>(high), std::numeric_limits<U>::digits) + static_cast<long double>(low);
}

// 大きな積の差で桁落ちする場合は、外積と丸め誤差がそれぞれUの値域の1/4未満なら
// 外積の絶対値を下位ビットから復元する。それを超えたときは上位ビットまで求める。
template<class T, class C>
[[gnu::always_inline]]
inline long double line_measure(const geo::Point<T, C>& p, const geo::Point<T, C>& a, const geo::Point<T, C>& b,
                                const geo::RealPoint& offset, const geo::RealPoint& d) {
    using U = std::conditional_t<(sizeof(T) <= 8), std::uint64_t, std::make_unsigned_t<T>>;
    const long double yx = offset.y * d.x;
    const long double value = offset.x * d.y - yx;
    constexpr long double eps = std::numeric_limits<long double>::epsilon();
    if (std::abs(yx) >= 1 / eps && std::abs(value) <= std::abs(yx) / 256) [[unlikely]] {
        constexpr long double limit = static_cast<long double>(std::numeric_limits<U>::max()) / 4;
        if (std::abs(value) < limit && std::abs(yx) * (8 * eps) < limit) {
            const U det = (U(p.x) - U(a.x)) * (U(b.y) - U(a.y)) - (U(p.y) - U(a.y)) * (U(b.x) - U(a.x));
            return static_cast<long double>(std::min(det, U(0) - det));
        }
        return linear_product_difference<U>(p, a, b);
    }
    return std::abs(value);
}
}
namespace geo {

template<class T, class C> RealPoint projection(const Point<T, C>& p, const Line<T, C>& l) {
    const RealPoint d = ::sirkit::detail::real_difference(l.b, l.a);
    if (d.x == 0 && d.y == 0) throw std::domain_error("degenerate line");
    RealPoint u = ::sirkit::detail::real_direction<T>(d);
    return to_real(l.a) + u * ::sirkit::detail::real_difference(p, l.a).dot(u);
}

template<class T, class C> RealPoint reflection(const Point<T, C>& p, const Line<T, C>& l) {
    RealPoint q = projection(p, l);
    return q + (q - to_real(p));
}

template<class T, class C> RealPoint closest_point(const Point<T, C>& p, const Segment<T, C>& s) {
    if (s.a == s.b) return to_real(s.a);
    const RealPoint d = ::sirkit::detail::real_difference(s.b, s.a);
    RealPoint u = ::sirkit::detail::real_direction<T>(d);
    long double along = ::sirkit::detail::real_difference(p, s.a).dot(u);
    if (along <= 0) return to_real(s.a);
    if (::sirkit::detail::real_difference(p, s.b).dot(u) >= 0) return to_real(s.b);
    return to_real(s.a) + u * along;
}

template<class T, class C> long double distance(const Point<T, C>& p, const Line<T, C>& l) {
    RealPoint d = ::sirkit::detail::real_difference(l.b, l.a);
    if (d.x == 0 && d.y == 0) throw std::domain_error("degenerate line");
    const RealPoint offset = ::sirkit::detail::real_difference(p, l.a);
    if constexpr (::sirkit::detail::direct_geo_length<T>)
        return ::sirkit::detail::line_measure(p, l.a, l.b, offset, d) / ::sirkit::detail::real_length<T>(d);
    else return std::abs(offset.cross(d.normalized()));
}

template<class T, class C> long double distance(const Point<T, C>& p, const Segment<T, C>& s) {
    RealPoint d = ::sirkit::detail::real_difference(s.b, s.a);
    const RealPoint offset = ::sirkit::detail::real_difference(p, s.a);
    if (d.x == 0 && d.y == 0) return ::sirkit::detail::real_length<T>(offset);
    long double length;
    if constexpr (::sirkit::detail::direct_geo_length<T>) length = ::sirkit::detail::real_length<T>(d);
    else d = d.normalized();
    if (offset.dot(d) <= 0) return ::sirkit::detail::real_length<T>(offset);
    const RealPoint end = ::sirkit::detail::real_difference(p, s.b);
    if (end.dot(d) >= 0) return ::sirkit::detail::real_length<T>(end);
    if constexpr (::sirkit::detail::direct_geo_length<T>) {
        if (d.x == 0) return std::abs(offset.x);
        if (d.y == 0) return std::abs(offset.y);
        return ::sirkit::detail::line_measure(p, s.a, s.b, offset, d) / length;
    } else return std::abs(offset.cross(d));
}

template<class T, class C> long double distance(const Segment<T, C>& s, const Segment<T, C>& t, Epsilon eps = {}) {
    if (intersects(s, t, eps)) return 0;
    return std::min({distance(s.a, t), distance(s.b, t), distance(t.a, s), distance(t.b, s)});
}

template<class T, class C> LineIntersection intersection(const Line<T, C>& l, const Line<T, C>& m, Epsilon eps = {}) {
    if (l.a == l.b || m.a == m.b) throw std::domain_error("degenerate line");
    C ux = C(l.b.x) - C(l.a.x), uy = C(l.b.y) - C(l.a.y);
    C vx = C(m.b.x) - C(m.a.x), vy = C(m.b.y) - C(m.a.y);
    C p = ux * vy, q = uy * vx, determinant = p - q;
    int sign;
    if constexpr (std::is_integral_v<T>) sign = (determinant > 0) - (determinant < 0);
    else sign = predicate_sign<T, C>(determinant, std::abs(p) + std::abs(q), eps);
    if (sign == 0) {
        if (orientation(l.a, l.b, m.a, eps) == 0) return {LineIntersectionKind::Coincident, std::nullopt};
        return {};
    }
    C wx = C(m.a.x) - C(l.a.x), wy = C(m.a.y) - C(l.a.y);
    long double t = static_cast<long double>(wx * vy - wy * vx) / static_cast<long double>(determinant);
    return {LineIntersectionKind::Point, RealPoint{static_cast<long double>(l.a.x) + t * static_cast<long double>(ux), static_cast<long double>(l.a.y) + t * static_cast<long double>(uy)}};
}

template<class T, class C> SegmentIntersection intersection(const Segment<T, C>& s, const Segment<T, C>& t, Epsilon eps = {}) {
    const std::array endpoints{s.a, s.b, t.a, t.b};
    std::array<int, 4> sides;
    std::array<bool, 4> contacts;
    if constexpr (::sirkit::detail::kExactFloatingSegment<C>) {
        sides = ::sirkit::detail::floating_segment_sides(s, t, eps);
        contacts = ::sirkit::detail::floating_segment_contacts(s, t, sides, eps);
    } else {
        contacts = {on_segment(s.a, t, eps), on_segment(s.b, t, eps),
                    on_segment(t.a, s, eps), on_segment(t.b, s, eps)};
    }
    std::array<Point<T, C>, 4> candidates;
    std::size_t n = 0;
    for (std::size_t i = 0; i < endpoints.size(); ++i)
        if (contacts[i]) candidates[n++] = endpoints[i];
    if (n != 0) {
        auto ends = std::minmax_element(candidates.begin(), candidates.begin() + static_cast<std::ptrdiff_t>(n));
        if (*ends.first == *ends.second) return {SegmentIntersectionKind::Point, {to_real(*ends.first)}};
        return {SegmentIntersectionKind::Overlap, {to_real(*ends.first), to_real(*ends.second)}};
    }
    if constexpr (::sirkit::detail::kExactFloatingSegment<C>) {
        if (!::sirkit::detail::segment_proper_crossing(sides)) return {};
        return {SegmentIntersectionKind::Point, {::sirkit::detail::floating_segment_crossing(s, t)}};
    } else {
        sides = {orientation(t.a, t.b, s.a, eps), orientation(t.a, t.b, s.b, eps),
                 orientation(s.a, s.b, t.a, eps), orientation(s.a, s.b, t.b, eps)};
        if (!::sirkit::detail::segment_proper_crossing(sides)) return {};
        C ux = C(s.b.x) - C(s.a.x), uy = C(s.b.y) - C(s.a.y);
        C vx = C(t.b.x) - C(t.a.x), vy = C(t.b.y) - C(t.a.y);
        C wx = C(t.a.x) - C(s.a.x), wy = C(t.a.y) - C(s.a.y);
        C determinant = ux * vy - uy * vx;
        if constexpr (!std::numeric_limits<C>::is_integer) {
            if (determinant == 0) return {};
        }
        long double ratio = static_cast<long double>(wx * vy - wy * vx) / static_cast<long double>(determinant);
        return {SegmentIntersectionKind::Point, {{static_cast<long double>(s.a.x) + ratio * static_cast<long double>(ux),
                                                  static_cast<long double>(s.a.y) + ratio * static_cast<long double>(uy)}}};
    }
}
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

#include <array>
#include <cstdint>
#include <vector>

// 中心が内部、かつ全4辺への距離が半径より大きいことが必要十分。接触は不可。
// この問題の座標・半径では答え<512。O(log 512)時間・O(1)領域。
int main() {
    sirkit::geo::PointI center; std::int64_t radius{};
    verify_in >> center.x >> center.y >> radius;
    std::vector<sirkit::geo::PointI> polygon(4);
    auto fits = [&](std::int64_t d) {
        polygon={{d,0},{0,d},{-d,0},{0,-d}};
        if (sirkit::geo::contains(polygon,center) != sirkit::geo::Location::Inside) return false;
        for (int i=0; i<4; ++i) {
            const sirkit::geo::Segment<std::int64_t> side{polygon[i],polygon[(i+1)%4]};
            if (sirkit::geo::distance(center,side) <= radius) return false;
        }
        return true;
    };
    std::int64_t low=0, high=512;
    while (high-low>1) {
        const auto middle=(low+high)/2;
        if (fits(middle)) high=middle; else low=middle;
    }
    verify_out << high << '\n';
}
