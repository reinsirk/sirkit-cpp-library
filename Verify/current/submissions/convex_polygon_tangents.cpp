#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 24157cb4307d54f13e9f8de58b6dcb265c0de40f5252ab1faeca47af6288ad17
// Verify: https://atcoder.jp/contests/abc286/tasks/abc286_h
// Submission: https://atcoder.jp/contests/abc286/submissions/81715642

// Library: Geometry/Convex_Polygon_Locator.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（凸多角形の単調性と回転キャリパー法）: https://info.atcoder.jp/entry/algorithm_lectures/convex_polygon
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/convex_polygon_locator.md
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
// [geo::Location]
// Location: containsの戻り値。Outside/Boundary/Insideは外部/境界/内部。
//
// [geo::ConvexPolygonLocator<T,C>]
// is_convex_polygon(vertices,strict=true): 時計・反時計回りの凸多角形なら真。false指定で辺上の中間点も許す。O(n+1)。
// ConvexPolygonLocator(vertices={}): 周回順の凸多角形を受け取る。重複する連続点と辺の中間点を除く。O(n+1)時間・領域。
// convex_polygon_view(vertices): 厳密な反時計回りのvectorまたはspan<const Point>をO(1)で参照。使用中は元の列を変えない。
// vertices(),size(),empty(): 反時計回りの頂点列（所有時は辞書順最小点から、参照時は入力順）、頂点数、空判定。各O(1)。添字はこの列の0始まり。
// locate(p): Outside/Boundary/Insideで外部・境界・内部を返す。空・点・線分も扱う。
// tangents(q): 外点から見た時計・反時計回りの端の接点の添字。見える辺は後者から前者へ反時計回り。外点以外はnullopt。
// nearest(q): 内部を含む最近点pointと距離distance。
// dot_extrema(u): 内積u・p、cross_extrema(u): 外積u×pのminimum,maximumと添字argmin,argmax。
// line_intersection(a,b,c): ax+by=cとの共通部分を(b,-a)の向きで返す。a,bの両方が0は不可。
// line_intersection(p,q),ray_intersection(p,q),segment_intersection(p,q): pからqへ向かう直線・半直線・線分との共通部分。
//   Section{count,first,last,through_interior}: 空0・点1・線分2、向き順の両端、内部と交わるか。p=qは線分のみ可。
// locateから交差まで各O(log(n+2))時間。以下の回転キャリパー法は各O(n+1)時間。
// edge_farthest_vertices(): 各辺を含む直線から最も遠い頂点の添字列。辺iは頂点iから次へ向かう。
// diameter(): 最遠点対の添字first,secondと二乗距離squared_distance。minimum_width(): 辺edge、対頂点vertex、幅width。
// 空のとき接点・最近点・内外積・直径・幅はnullopt。座標とその差、積、内外積の各項と和差、二乗距離は符号付き整数型Cに収める。
// 交点・最近点の座標と距離・幅はlong doubleの近似値。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <span>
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

#ifndef SIRKIT_GEO_LOCATION_DEFINED
#define SIRKIT_GEO_LOCATION_DEFINED
namespace geo {
enum class Location { Outside, Boundary, Inside };
}
#endif

#ifndef SIRKIT_GEO_CONVEX_POLYGON_LOCATOR_DEFINED
#define SIRKIT_GEO_CONVEX_POLYGON_LOCATOR_DEFINED
namespace geo {

// All turns must agree, and the edges must make exactly one revolution.
// A star polygon can pass the turn test alone.
template <std::signed_integral T, class C>
    requires(std::numeric_limits<C>::is_integer && std::numeric_limits<C>::is_signed)
[[nodiscard]] bool is_convex_polygon(const std::vector<Point<T, C>> &vertices, bool strict = true)
{
    const auto n = vertices.size();
    if (n < 3)
    {
        return false;
    }
    int direction = 0;
    std::size_t changes = 0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto &a = vertices[i == 0 ? n - 1 : i - 1];
        const auto &b = vertices[i];
        const auto &c = vertices[i + 1 == n ? 0 : i + 1];
        if (a == b)
        {
            return false;
        }
        const bool reversal = (a < b) != (b < c);
        changes += reversal;
        const int turn = orientation(a, b, c);
        if (turn == 0)
        {
            if (strict || reversal)
            {
                return false;
            }
        }
        else
        {
            if (direction == -turn)
            {
                return false;
            }
            direction = turn;
        }
    }
    return changes == 2;
}

template <std::signed_integral T = std::int64_t, class C = DefaultCalc<T>, bool Borrowed = false>
    requires(std::numeric_limits<C>::is_integer && std::numeric_limits<C>::is_signed)
class ConvexPolygonLocator
{
    using P = Point<T, C>;
    using Vertices = std::conditional_t<Borrowed, std::span<const P>, std::vector<P>>;

public:
    template <std::size_t Extent>
    explicit ConvexPolygonLocator(std::span<const P, Extent> vertices) requires(Borrowed)
        : vertices_(vertices)
    {
    }

    explicit ConvexPolygonLocator(std::vector<P> vertices = {}) requires(!Borrowed)
        : vertices_(std::move(vertices))
    {
        vertices_.erase(std::unique(vertices_.begin(), vertices_.end()), vertices_.end());
        if (vertices_.size() > 1 && vertices_.front() == vertices_.back())
        {
            vertices_.pop_back();
        }
        if (vertices_.size() < 2)
        {
            return;
        }

        auto pivot = std::min_element(vertices_.begin(), vertices_.end());
        std::rotate(vertices_.begin(), pivot, vertices_.end());
        const int direction = orientation(vertices_.front(), vertices_[1], vertices_.back());
        if (direction == 0)
        {
            const auto last = *std::max_element(vertices_.begin(), vertices_.end());
            vertices_.resize(2);
            vertices_[1] = last;
            return;
        }
        if (direction < 0)
        {
            std::reverse(vertices_.begin() + 1, vertices_.end());
        }
        std::size_t kept = 1;
        for (std::size_t i = 1; i < vertices_.size(); ++i)
        {
            const auto vertex = vertices_[i];
            while (kept >= 2 && orientation(vertices_[kept - 2], vertices_[kept - 1], vertex) == 0)
            {
                --kept;
            }
            vertices_[kept++] = vertex;
        }
        if (orientation(vertices_[kept - 2], vertices_[kept - 1], vertices_[0]) == 0)
        {
            --kept;
        }
        vertices_.resize(kept);
    }

    [[nodiscard]] Location locate(const P &point) const
    {
        const auto n = vertices_.size();
        if (n == 0)
        {
            return Location::Outside;
        }
        if (n == 1)
        {
            return point == vertices_[0] ? Location::Boundary : Location::Outside;
        }
        const auto &origin = vertices_[0];
        const int low = orientation(origin, vertices_[1], point);
        if (n == 2)
        {
            return low == 0 ? OnRaySegment(vertices_[1], point) : Location::Outside;
        }
        const int high = orientation(origin, vertices_.back(), point);
        if (low < 0 || high > 0)
        {
            return Location::Outside;
        }
        if (low == 0)
        {
            return OnRaySegment(vertices_[1], point);
        }
        if (high == 0)
        {
            return OnRaySegment(vertices_.back(), point);
        }

        std::size_t left = 1, right = n - 1;
        while (right - left > 1)
        {
            const std::size_t middle = left + (right - left) / 2;
            if (orientation(origin, vertices_[middle], point) >= 0)
            {
                left = middle;
            }
            else
            {
                right = middle;
            }
        }
        const int side = orientation(vertices_[left], vertices_[right], point);
        if (side < 0)
        {
            return Location::Outside;
        }
        return side == 0 ? Location::Boundary : Location::Inside;
    }

    struct Tangents
    {
        std::size_t clockwise, counterclockwise;
    };

    struct Nearest
    {
        RealPoint point;
        long double distance;
    };

    struct DotExtrema
    {
        C minimum, maximum;
        std::size_t argmin, argmax;
    };

    using CrossExtrema = DotExtrema;

    struct Section
    {
        int count = 0;
        RealPoint first{}, last{};
        bool through_interior = false;
    };

    struct Diameter
    {
        std::size_t first, second;
        C squared_distance;
    };

    struct Width
    {
        std::size_t edge, vertex;
        long double width;
    };

    [[nodiscard]] const Vertices &vertices() const &
    {
        return vertices_;
    }

    const Vertices &vertices() const && = delete;

    [[nodiscard]] std::size_t size() const
    {
        return vertices_.size();
    }

    [[nodiscard]] bool empty() const
    {
        return vertices_.empty();
    }

    [[nodiscard]] std::optional<Tangents> tangents(const P &q) const
    {
        if (empty() || locate(q) != Location::Outside)
        {
            return std::nullopt;
        }
        auto turn = [&](std::size_t i, std::size_t j) {
            return orientation(q, vertices_[i], vertices_[j]);
        };
        if (size() == 2 && turn(0, 1) == 0)
        {
            const std::size_t near = (q < vertices_[0]) == (vertices_[0] < vertices_[1]) ? 0 : 1;
            return Tangents{near, near};
        }
        auto [low, high] = Extrema([&](std::size_t i, std::size_t j) {
            const int slope = turn(i, j);
            return slope != 0 ? slope > 0 : i < j;
        });
        if (turn(Prev(low), low) == 0)
        {
            low = Prev(low);
        }
        if (turn(high, Next(high)) == 0)
        {
            high = Next(high);
        }
        return Tangents{low, high};
    }

    [[nodiscard]] std::optional<Nearest> nearest(const P &q) const
    {
        if (empty())
        {
            return std::nullopt;
        }
        const auto ends = tangents(q);
        if (!ends)
        {
            return Nearest{to_real(q), 0};
        }
        const auto start = ends->counterclockwise;
        const auto end = ends->clockwise;
        const auto edge = FirstOnChain(start, end, [&](std::size_t i) {
            const auto &b = vertices_[Next(i)];
            return Along(vertices_[i], b, q, b) >= 0;
        });
        const auto &a = vertices_[edge];
        if (edge == end)
        {
            return Nearest{to_real(a), std::sqrt(Real(a.dist2(q)))};
        }
        const auto &b = vertices_[Next(edge)];
        const C from = Along(a, b, a, q);
        if (from <= 0)
        {
            return Nearest{to_real(a), std::sqrt(Real(a.dist2(q)))};
        }
        const C to = Along(a, b, q, b);
        const auto foot = Interpolate(a, b, Real(from), Real(to));
        return Nearest{foot, std::abs(Real(a.orient(b, q))) / std::sqrt(Real(a.dist2(b)))};
    }

    [[nodiscard]] std::optional<DotExtrema> dot_extrema(const P &direction) const
    {
        return ExtremalValues([&](std::size_t i) { return vertices_[i].dot(direction); });
    }

    [[nodiscard]] std::optional<CrossExtrema> cross_extrema(const P &direction) const
    {
        return ExtremalValues([&](std::size_t i) { return direction.cross(vertices_[i]); });
    }

    [[nodiscard]] Section line_intersection(C a, C b, C c) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (a == 0 && b == 0)
        {
            throw std::invalid_argument("line_intersection: zero normal");
        }
#endif
        auto dot = [&](std::size_t i) -> C {
            return a * C(vertices_[i].x) + b * C(vertices_[i].y);
        };
        const auto chord = Slice(dot, c, b > 0 || (b == 0 && a < 0));
        return Evaluate(chord, dot, c);
    }

    [[nodiscard]] Section line_intersection(const P &p, const P &q) const
    {
        return Clip(p, q, Extent::Line);
    }

    [[nodiscard]] Section ray_intersection(const P &p, const P &q) const
    {
        return Clip(p, q, Extent::Ray);
    }

    [[nodiscard]] Section segment_intersection(const P &p, const P &q) const
    {
        return Clip(p, q, Extent::Segment);
    }

    [[nodiscard]] std::vector<std::size_t> edge_farthest_vertices() const
    {
        std::vector<std::size_t> result(size());
        Calipers([&](std::size_t i, std::size_t j) { result[i] = j; });
        return result;
    }

    [[nodiscard]] std::optional<Diameter> diameter() const
    {
        if (empty())
        {
            return std::nullopt;
        }
        Diameter best{0, 0, 0};
        auto consider = [&](std::size_t i, std::size_t j) {
            const auto squared = vertices_[i].dist2(vertices_[j]);
            if (squared > best.squared_distance)
            {
                best = {i, j, squared};
            }
        };
        if (size() == 2)
        {
            consider(0, 1);
        }
        Calipers(consider);
        return best;
    }

    [[nodiscard]] std::optional<Width> minimum_width() const requires(std::numeric_limits<C>::is_bounded)
    {
        if (empty())
        {
            return std::nullopt;
        }
        Width best{};
        C area = 0, length2 = 0;
        Calipers([&](std::size_t i, std::size_t j) {
            const auto &a = vertices_[i];
            const auto &b = vertices_[Next(i)];
            const C next_area = a.orient(b, vertices_[j]);
            const C next_length2 = a.dist2(b);
            if (area == 0 || Narrower(next_area, next_length2, area, length2))
            {
                area = next_area;
                length2 = next_length2;
                best.edge = i;
                best.vertex = j;
            }
        });
        if (area != 0)
        {
            best.width = Real(area) / std::sqrt(Real(length2));
        }
        return best;
    }

private:
    using Real = long double;

    [[nodiscard]] std::size_t Prev(std::size_t i) const
    {
        return (i == 0 ? size() : i) - 1;
    }

    [[nodiscard]] std::size_t Next(std::size_t i) const
    {
        return i + 1 == size() ? 0 : i + 1;
    }

    [[nodiscard]] std::size_t Wrap(std::size_t i) const
    {
        return i < size() ? i : i - size();
    }

    // Find the first true vertex on [l,r) in cyclic order, or return r.
    template <class Test>
    [[nodiscard]] std::size_t FirstOnChain(std::size_t l, std::size_t r, Test test) const
    {
        if (r < l)
        {
            r += size();
        }
        while (l < r)
        {
            const auto m = l + (r - l) / 2;
            if (test(Wrap(m)))
            {
                r = m;
            }
            else
            {
                l = m + 1;
            }
        }
        return Wrap(l);
    }

    // After tie breaking, each of the two slopes forms one cyclic interval.
    // Split the cycle at an edge opposite in slope to edge 0. A same-slope
    // edge before the split is above the pivot, one after it is below.
    template <class Less>
    [[nodiscard]] std::pair<std::size_t, std::size_t> Extrema(Less less) const
    {
        if (size() == 1)
        {
            return {0, 0};
        }
        const bool up = less(0, 1);
        auto same = [&](std::size_t i) { return less(i, Next(i)) == up; };
        std::size_t l = 1, r = size(), m;
        while (true)
        {
            m = l + (r - l) / 2;
            if (r - l == 1 || !same(m))
            {
                break;
            }
            if (less(0, m) == up)
            {
                l = m + 1;
            }
            else
            {
                r = m;
            }
        }
        const auto a = FirstOnChain(l, m, [&](std::size_t i) { return !same(i); });
        const auto b = FirstOnChain(Next(m), Wrap(r), same);
        return up ? std::pair{b, a} : std::pair{a, b};
    }

    template <class Value>
    [[nodiscard]] std::pair<std::size_t, std::size_t> ProjectionExtrema(Value value) const
    {
        return Extrema([&](std::size_t i, std::size_t j) {
            const C a = value(i), b = value(j);
            return a != b ? a < b : i < j;
        });
    }

    template <class Value>
    [[nodiscard]] std::optional<DotExtrema> ExtremalValues(Value value) const
    {
        if (empty())
        {
            return std::nullopt;
        }
        const auto [lo, hi] = ProjectionExtrema(value);
        return DotExtrema{value(lo), value(hi), lo, hi};
    }

    static C Along(const P &a, const P &b, const P &p, const P &q)
    {
        return (C(b.x) - a.x) * (C(q.x) - p.x) + (C(b.y) - a.y) * (C(q.y) - p.y);
    }

    static RealPoint Interpolate(const P &a, const P &b, Real from, Real to)
    {
        const bool near = from <= to;
        if constexpr (std::numeric_limits<T>::digits < std::numeric_limits<Real>::digits)
        {
            const auto x = to_real(near ? a : b);
            const auto y = to_real(near ? b : a);
            return x + (y - x) * (std::min(from, to) / (from + to));
        }
        else
        {
            const auto &x = near ? a : b;
            const auto &y = near ? b : a;
            const RealPoint delta{Real(C(y.x) - C(x.x)), Real(C(y.y) - C(x.y))};
            return to_real(x) + delta * (std::min(from, to) / (from + to));
        }
    }

    enum class Extent
    {
        Line,
        Ray,
        Segment
    };

    // i == j identifies a vertex. Otherwise the cut is on the open edge
    // with value(i) < c < value(j), regardless of the boundary order.
    struct Hit
    {
        std::size_t i, j;
    };

    struct Chord
    {
        int count = 0;
        Hit first{}, last{};
        bool interior = false;
    };

    template <class Value>
    [[nodiscard]] Chord Slice(Value value, C c, bool forward) const
    {
        if (empty())
        {
            return {};
        }
        const auto [lo, hi] = ProjectionExtrema(value);
        const C low = value(lo), high = value(hi);
        if (low > c || high < c)
        {
            return {};
        }
        if (low == c || high == c)
        {
            const auto i = low == c ? lo : hi;
            const auto j = value(Next(i)) == c ? Next(i) : Prev(i);
            if (i == j || value(j) != c)
            {
                return {1, {i, i}, {i, i}};
            }
            return ((vertices_[i] < vertices_[j]) == forward)
                       ? Chord{2, {i, i}, {j, j}}
                       : Chord{2, {j, j}, {i, i}};
        }
        if (size() == 2)
        {
            return {1, {lo, hi}, {lo, hi}};
        }
        const auto l = FirstOnChain(hi, lo, [&](std::size_t i) { return value(i) <= c; });
        const auto r = FirstOnChain(lo, hi, [&](std::size_t i) { return value(i) >= c; });
        return {2, {l, value(l) == c ? l : Prev(l)}, {value(r) == c ? r : Prev(r), r}, true};
    }

    static Real Gap(C high, C low)
    {
        return (high >= 0 && low < 0) ? Real(high) - Real(low) : Real(high - low);
    }

    template <class Value>
    [[nodiscard]] RealPoint Position(Hit hit, Value value, C c) const
    {
        const auto &p = vertices_[hit.i];
        if (hit.i == hit.j)
        {
            return to_real(p);
        }
        // 多倍長の法線では内積差の和が実数の範囲を超え得る。両方を同じ倍率で縮める。
        // 差を取る前に2で割れば、符号が異なるときも中間値をCに収められる。
        constexpr int bits = std::numeric_limits<Real>::max_exponent - 4;
        if constexpr (!std::numeric_limits<C>::is_bounded || std::numeric_limits<C>::digits > bits)
        {
            const C low = value(hit.i), high = value(hit.j);
            const C scale = (high / 2 - low / 2) >> bits;
            if (scale != 0)
            {
                const C from = (c / 2 - low / 2) / scale;
                const C to = (high / 2 - c / 2) / scale;
                return Interpolate(p, vertices_[hit.j], Real(from), Real(to));
            }
            return Interpolate(p, vertices_[hit.j], Gap(c, low), Gap(high, c));
        }
        else
        {
            return Interpolate(p, vertices_[hit.j], Gap(c, value(hit.i)), Gap(value(hit.j), c));
        }
    }

    template <class Value>
    [[nodiscard]] Section Evaluate(const Chord &chord, Value value, C c) const
    {
        if (chord.count == 0)
        {
            return {};
        }
        const auto first = Position(chord.first, value, c);
        const auto last = chord.count == 1 ? first : Position(chord.last, value, c);
        return {chord.count, first, last, chord.interior};
    }

    // Sign of (hit - point) along the query line. This keeps the topology
    // exact even if the real-valued coordinates round to the same number.
    [[nodiscard]] int Compare(Hit hit, const P &point, bool forward) const
    {
        const auto &a = vertices_[hit.i];
        if (hit.i != hit.j)
        {
            return orientation(a, vertices_[hit.j], point);
        }
        const int order = (point < a) - (a < point);
        return forward ? order : -order;
    }

    [[nodiscard]] Section Clip(const P &p, const P &q, Extent extent) const
    {
        if (p == q)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (extent != Extent::Segment)
            {
                throw std::invalid_argument("convex polygon: zero direction");
            }
#endif
            const auto location = locate(p);
            if (location == Location::Outside)
            {
                return {};
            }
            return {1, to_real(p), to_real(p), location == Location::Inside};
        }
        auto value = [&](std::size_t i) { return p.orient(q, vertices_[i]); };
        const bool forward = p < q;
        const auto chord = Slice(value, 0, forward);
        if (extent == Extent::Line || chord.count == 0)
        {
            return Evaluate(chord, value, 0);
        }
        const int end = Compare(chord.last, p, forward);
        const int begin = extent == Extent::Segment ? Compare(chord.first, q, forward) : -1;
        if (end < 0 || begin > 0)
        {
            return {};
        }
        if (end == 0 || begin == 0)
        {
            const auto point = to_real(end == 0 ? p : q);
            return {1, point, point};
        }
        if (chord.count == 1)
        {
            return Evaluate(chord, value, 0);
        }
        const auto first = Compare(chord.first, p, forward) <= 0 ? to_real(p) : Position(chord.first, value, 0);
        const auto last = extent == Extent::Segment && Compare(chord.last, q, forward) >= 0 ? to_real(q) : Position(chord.last, value, 0);
        return {2, first, last, chord.interior};
    }

    [[nodiscard]] C AlongCross(std::size_t i, std::size_t j) const
    {
        const auto &a = vertices_[i];
        const auto &b = vertices_[Next(i)];
        const auto &p = vertices_[j];
        const auto &q = vertices_[Next(j)];
        return (C(b.x) - a.x) * (C(q.y) - p.y) - (C(b.y) - a.y) * (C(q.x) - p.x);
    }

    // Stop at the first maximizer. Edge j is parallel in the tied case.
    template <class Visit>
    void Calipers(Visit visit) const
    {
        if (size() < 3)
        {
            return;
        }
        std::size_t j = 1;
        for (std::size_t i = 0; i < size(); ++i)
        {
            while (AlongCross(i, j) > 0)
            {
                j = Next(j);
            }
            visit(i, j);
        }
    }

    // Three positive factors, most significant 32-bit word first.
    static auto WidthProduct(C area, C opposite_length2)
    {
        constexpr std::size_t kWords = (std::numeric_limits<C>::digits + 31) / 32;
        using Product = std::array<std::uint32_t, 3 * kWords>;
        Product product{};
        for (std::size_t i = 0; i < kWords; ++i)
        {
            product[product.size() - 1 - i] = static_cast<std::uint32_t>((area >> (32 * i)) & UINT32_MAX);
        }
        std::size_t used = kWords;
        for (const C factor : {area, opposite_length2})
        {
            Product next{};
            for (std::size_t i = 0; i < kWords; ++i)
            {
                const auto part = static_cast<std::uint32_t>((factor >> (32 * i)) & UINT32_MAX);
                std::uint64_t carry = 0;
                for (std::size_t j = 0; j < used; ++j)
                {
                    auto &word = next[next.size() - 1 - i - j];
                    carry += std::uint64_t(part) * product[product.size() - 1 - j] + word;
                    word = static_cast<std::uint32_t>(carry);
                    carry >>= 32;
                }
                next[next.size() - 1 - i - used] = static_cast<std::uint32_t>(carry);
            }
            product = next;
            used += kWords;
        }
        return product;
    }

    // Compare a^2/x and b^2/y. Close candidates need up to three times
    // the bit width of C, even when every individual determinant fits.
    static bool Narrower(C a, C x, C b, C y)
    {
        if (a == b)
        {
            return x > y;
        }
        const auto lhs = Real(a) * Real(a) * Real(y);
        const auto rhs = Real(b) * Real(b) * Real(x);
        if (std::abs(lhs - rhs) > std::max(lhs, rhs) * (16 * std::numeric_limits<Real>::epsilon()))
        {
            return lhs < rhs;
        }
        return WidthProduct(a, y) < WidthProduct(b, x);
    }

    [[nodiscard]] Location OnRaySegment(const P &end, const P &point) const
    {
        if constexpr (Borrowed)
        {
            if (end < vertices_[0])
            {
                return end <= point && point <= vertices_[0] ? Location::Boundary : Location::Outside;
            }
        }
        return vertices_[0] <= point && point <= end ? Location::Boundary : Location::Outside;
    }

    Vertices vertices_;
};

template <std::signed_integral T, class C, std::size_t Extent>
[[nodiscard]] auto convex_polygon_view(std::span<const Point<T, C>, Extent> vertices)
{
    return ConvexPolygonLocator<T, C, true>(vertices);
}

template <std::signed_integral T, class C>
[[nodiscard]] auto convex_polygon_view(const std::vector<Point<T, C>> &vertices)
{
    return convex_polygon_view(std::span<const Point<T, C>>(vertices));
}

template <std::signed_integral T, class C>
auto convex_polygon_view(const std::vector<Point<T, C>> &&) = delete;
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
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

int main()
{
    using Point = sirkit::geo::Point<std::int64_t, std::int64_t>;
    int n = 0;
    if (!(verify_in >> n))
    {
        return 0;
    }
    std::vector<Point> vertices(n);
    for (auto &p : vertices)
    {
        verify_in >> p.x >> p.y;
    }
    Point s, t;
    verify_in >> s.x >> s.y >> t.x >> t.y;
    const auto polygon = sirkit::geo::convex_polygon_view(vertices);
    verify_out.fixed(14);
    if (!polygon.segment_intersection(s, t).through_interior)
    {
        verify_out << s.dist(t) << '\n';
        return 0;
    }

    const auto from = polygon.tangents(s).value();
    const auto to = polygon.tangents(t).value();
    std::vector<long double> prefix(n + 1);
    for (int i = 0; i < n; ++i)
    {
        prefix[i + 1] = prefix[i] + vertices[i].dist(vertices[i + 1 == n ? 0 : i + 1]);
    }
    auto answer = std::numeric_limits<long double>::infinity();
    for (const auto i : {from.clockwise, from.counterclockwise})
    {
        for (const auto j : {to.clockwise, to.counterclockwise})
        {
            const auto arc = std::abs(prefix[i] - prefix[j]);
            const auto detour = std::min(arc, prefix.back() - arc);
            answer = std::min(answer, s.dist(vertices[i]) + detour + vertices[j].dist(t));
        }
    }
    verify_out << answer << '\n';
}
