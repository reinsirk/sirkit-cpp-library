#ifndef SIRKIT_GEO_POLYGON_DEFINED
#define SIRKIT_GEO_POLYGON_DEFINED
namespace geo {
// SIRKIT_API_BEGIN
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
// SIRKIT_API_END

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
namespace reinsirk::detail {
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
    return reinsirk::detail::convex_hull_impl<false>(std::move(points), eps);
}

}
#ifndef SIRKIT_CONVEX_HULL_SORTED_DEFINED
#define SIRKIT_CONVEX_HULL_SORTED_DEFINED
template<class T, class C>
std::vector<geo::Point<T, C>> convex_hull_sorted(std::vector<geo::Point<T, C>> points, geo::Epsilon eps = {}) {
    return reinsirk::detail::convex_hull_impl<true>(std::move(points), eps);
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
