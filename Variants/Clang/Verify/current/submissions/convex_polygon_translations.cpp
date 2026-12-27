#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://atcoder.jp/contests/abc251/tasks/abc251_g

// Library: Geometry/Convex_Polygon_Locator.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Geometry/Convex_Polygon_Locator.cpp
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


// Library: Geometry/Half_Plane_Intersection.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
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


#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    using Point = sirkit::geo::Point<std::int64_t, std::int64_t>;
    int n;
    verify_in >> n;
    std::vector<Point> vertices(n);
    for (auto &p : vertices)
    {
        verify_in >> p.x >> p.y;
    }
    int m;
    verify_in >> m;
    std::vector<Point> translations(m);
    for (auto &p : translations)
    {
        verify_in >> p.x >> p.y;
    }
    const auto hull = sirkit::geo::convex_hull(std::move(translations));
    const auto shifts = sirkit::geo::convex_polygon_view(hull);
    std::vector<sirkit::HalfPlane> constraints;
    constraints.reserve(n);
    for (int i = 0; i < n; ++i)
    {
        const auto normal = (vertices[i] - vertices[i + 1 == n ? 0 : i + 1]).rotated90();
        constraints.push_back({normal.x, normal.y, normal.dot(vertices[i]) + shifts.dot_extrema(normal)->minimum});
    }
    const sirkit::HalfPlaneIndex index(constraints);
    int q;
    verify_in >> q;
    while (q-- != 0)
    {
        Point p;
        verify_in >> p.x >> p.y;
        verify_out << (index.contains({p.x, p.y}) ? "Yes\n" : "No\n");
    }
}
