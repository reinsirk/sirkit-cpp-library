#ifndef SIRKIT_GEO_CONVEX_POLYGON_LOCATOR_DEFINED
#define SIRKIT_GEO_CONVEX_POLYGON_LOCATOR_DEFINED
namespace geo {
// SIRKIT_API_BEGIN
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
// SIRKIT_API_END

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
