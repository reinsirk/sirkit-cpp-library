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
#if defined(__GNUC__) || defined(__clang__)
[[gnu::always_inline]]
#endif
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
// SIRKIT_API_BEGIN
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
// SIRKIT_API_END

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
