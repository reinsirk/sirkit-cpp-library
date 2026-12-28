// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Geometry/Polygon_Area_Bisectors.cpp
// 参考（面積を二等分する直線）: https://info.atcoder.jp/entry/algorithm_lectures/convex_polygon
// 参考（指定点）: https://codeforces.com/problemset/problem/799/G
// 参考（弦の長さ）: https://judge.u-aizu.ac.jp/onlinejudge/description.jsp?id=1394
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/polygon_area_bisectors.md
//
// API一覧
// PolygonAreaBisectors(vertices): 正の面積を持つ凸多角形を周回順に渡す。O(n)時間・領域。
// Pointはpair<int64_t,int64_t>。頂点と照会点の座標は絶対値10^9以下。時計回り・辺上の中間点も可。
// 同じ点を続けたり、末尾に先頭を重ねたりしない。size()は頂点数。コピーはO(1)、移動元は空。
// bisect(p): pを通り面積を二等分する直線と境界の交点を1組返す。点は外部でもよい。O(log n)時間。
// BoundaryPoint{edge,ratio}: 0始まりの頂点edgeから次の頂点までの比。position(point)で座標を得る。
// length_range(): 面積を二等分するすべての弦の最小長と最大長を返す。O(n)時間。
// 比・座標・長さはlong doubleの近似値。各照会の追加領域はO(1)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_POLYGON_AREA_BISECTORS_DEFINED
#define SIRKIT_POLYGON_AREA_BISECTORS_DEFINED

class PolygonAreaBisectors
{
public:
    using Point = std::pair<std::int64_t, std::int64_t>;
    struct BoundaryPoint
    {
        std::size_t edge;
        long double ratio;
    };

    explicit PolygonAreaBisectors(std::span<const Point> vertices)
        : data_(std::make_shared<const Data>(vertices))
    {
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return data_ ? data_->v.size() : 0;
    }

    [[nodiscard]] std::pair<long double, long double> position(BoundaryPoint p) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (p.edge >= size() || !(0 <= p.ratio && p.ratio <= 1))
        {
            throw std::out_of_range("PolygonAreaBisectors: boundary point");
        }
#endif
        const auto &a = data_->v[p.edge];
        const auto &b = data_->v[data_->next(p.edge)];
        return {a.first + p.ratio * (b.first - a.first), a.second + p.ratio * (b.second - a.second)};
    }

    // 両端を境界に沿って進め、どちらかが頂点に達した弦だけを記録する。
    // 最後の弦は最初の弦の逆向き。符号が単調でなくても異符号の区間を半減できる。
    [[nodiscard]] std::pair<BoundaryPoint, BoundaryPoint> bisect(Point p) const
    {
        CheckCoordinate(p);
        const auto &events = Events();
        std::size_t lo = 0, hi = events.size() - 1;
        auto left = data_->side(events.front(), p);
        if (left == 0)
        {
            return events.front().chord();
        }
        auto right = -left;
        while (hi - lo > 1)
        {
            const auto mid = (lo + hi) / 2;
            const auto value = data_->side(events[mid], p);
            if (value == 0)
            {
                return events[mid].chord();
            }
            if ((value < 0) == (left < 0))
            {
                lo = mid;
                left = value;
            }
            else
            {
                hi = mid;
                right = value;
            }
        }
        return data_->between(events[lo], events[hi], p,
                              events[lo].normalize(left), events[hi].normalize(right));
    }

    [[nodiscard]] std::pair<long double, long double> length_range() const
    {
        const auto &events = Events();
        Real minimum = std::numeric_limits<Real>::max(), maximum = 0;
        auto d = data_->direction(events.front());
        for (std::size_t k = 1; k < events.size(); ++k)
        {
            const auto &e = events[k - 1];
            const auto length = Norm(d);
            minimum = std::min(minimum, length);
            maximum = std::max(maximum, length);
            const auto other = data_->direction(events[k]);
            data_->shorten(e, d, other, minimum);
            d = other;
        }
        return {minimum, maximum};
    }

private:
    using Int = std::int64_t;
    using Real = long double;
    using Vector = std::pair<Real, Real>;

    static void CheckCoordinate([[maybe_unused]] Point p)
    {
#ifndef SKIP_RUNTIME_CHECKS
        constexpr Int limit = 1000000000;
        if (p.first < -limit || p.first > limit || p.second < -limit || p.second > limit)
        {
            throw std::out_of_range("PolygonAreaBisectors: coordinate");
        }
#endif
    }

    static Point Subtract(Point a, Point b)
    {
        return {a.first - b.first, a.second - b.second};
    }

    static Int Det(Point a, Point b)
    {
        return a.first * b.second - a.second * b.first;
    }

    static Int Turn(Point p, Point a, Point b)
    {
        return Det(Subtract(a, p), Subtract(b, p));
    }

    static Real Norm(Vector u)
    {
        return std::sqrt(u.first * u.first + u.second * u.second);
    }

    // 重みと外積の積を加えてから丸める。二等分線に極めて近い照会点でも符号が変わらない。
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
    using Sum = __int128_t;
#else
    using Sum = Real;
#endif
    static Sum WeightedSum(Int x, Int y, Int a, Int b)
    {
#if defined(__SIZEOF_INT128__) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        return static_cast<Sum>(x) * a + static_cast<Sum>(y) * b;
#else
        using Word = std::uint64_t;
        struct Wide
        {
            Word high, low;
            Wide negate() const { return {~high + (low == 0), Word{0} - low}; }
        };
        const auto product = [](Int value, Int weight)
        {
            constexpr auto mask = Word{0xffffffff};
            const auto u = static_cast<Word>(std::abs(value)), v = static_cast<Word>(weight);
            const auto low = (u & mask) * (v & mask);
            const auto mid = (u >> 32) * (v & mask) + (low >> 32);
            const auto top = (u & mask) * (v >> 32) + (mid & mask);
            const Wide result{(u >> 32) * (v >> 32) + (mid >> 32) + (top >> 32),
                              (top << 32) | (low & mask)};
            return value < 0 ? result.negate() : result;
        };
        const auto l = product(x, a), r = product(y, b);
        const auto low = l.low + r.low;
        const Wide sum{l.high + r.high + (low < l.low), low};
        const bool negative = (sum.high >> 63) != 0;
        const auto magnitude = negative ? sum.negate() : sum;
        const Real result = static_cast<Real>(magnitude.high) * 0x1p64L + magnitude.low;
        return negative ? -result : result;
#endif
    }

    struct Event
    {
        std::size_t i, j;
        Int a, b;
        bool second;

        Real normalize(Sum value) const
        {
            return b == 0 ? static_cast<Real>(value) : static_cast<Real>(value) / (static_cast<Real>(a) + b);
        }

        Real mix(Int x, Int y) const
        {
            return static_cast<Real>(WeightedSum(x, y, a, b)) / (static_cast<Real>(a) + b);
        }

        std::pair<BoundaryPoint, BoundaryPoint> chord() const
        {
            const Real t = b / (static_cast<Real>(a) + b);
            return {{i, second ? 0 : t}, {j, second ? t : 0}};
        }
    };

    struct Data
    {
        std::vector<Point> v;
        std::vector<Event> events;

        std::size_t next(std::size_t i) const
        {
            return i + 1 == v.size() ? 0 : i + 1;
        }

#ifndef SKIP_RUNTIME_CHECKS
        void validate() const
        {
            for (auto p : v)
            {
                CheckCoordinate(p);
            }
            int sign = 0;
            std::size_t changes = 0;
            for (std::size_t i = 0; i < v.size(); ++i)
            {
                const auto a = v[i], b = v[next(i)], c = v[next(next(i))];
                const bool change = (a < b) != (b < c);
                changes += change;
                const auto turn = Turn(a, b, c);
                const auto side = (turn > 0) - (turn < 0);
                if (a == b || (side == 0 && change) || side * sign < 0)
                {
                    throw std::invalid_argument("PolygonAreaBisectors: expected convex polygon");
                }
                if (side != 0)
                {
                    sign = side;
                }
            }
            if (changes != 2)
            {
                throw std::invalid_argument("PolygonAreaBisectors: expected one circuit");
            }
        }
#endif
        explicit Data(std::span<const Point> vertices) : v(vertices.begin(), vertices.end())
        {
#ifndef SKIP_RUNTIME_CHECKS
            validate();
#endif
            const auto n = v.size();
            std::vector<Int> prefix(n);
            for (std::size_t i = 1; i + 1 < n; ++i)
            {
                prefix[i + 1] = prefix[i] + Turn(v[0], v[i], v[i + 1]);
            }
            const auto total = std::abs(prefix.back());
            const auto difference = [&](std::size_t i, std::size_t j)
            {
                const auto end = j == n ? 0 : j;
                const auto area = std::abs((j == n ? prefix.back() : prefix[j]) - prefix[i] -
                                           Turn(v[0], v[i], v[end]));
                return area - (total - area);
            };
            events.reserve(n + 1);
            std::size_t i = 0, j = 1;
            while (difference(0, j + 1) <= 0)
            {
                ++j;
            }
            events.push_back({0, j, difference(0, j + 1), -difference(0, j), true});
            while (j < n)
            {
                const auto to = next(j);
                const auto d = difference(i + 1, j + 1);
                if (d > 0)
                {
                    ++i;
                    events.push_back({i, j, d, -difference(i, j), true});
                }
                else if (d < 0)
                {
                    ++j;
                    events.push_back({i, to, -d, difference(i, j), false});
                }
                else
                {
                    ++i;
                    ++j;
                    events.push_back({i, to, 1, 0, true});
                }
            }
        }

        Sum side(const Event &e, Point p) const
        {
            const auto a = v[e.i], b = v[e.j];
            const auto start = Turn(p, a, b);
            if (e.b == 0)
            {
                return start;
            }
            const auto end = e.second ? Turn(p, a, v[next(e.j)]) : Turn(p, v[next(e.i)], b);
            return WeightedSum(start, end, e.a, e.b);
        }

        Vector direction(const Event &e) const
        {
            const auto start = Subtract(v[e.j], v[e.i]);
            const auto end = e.second ? Subtract(v[next(e.j)], v[e.i]) : Subtract(v[e.j], v[next(e.i)]);
            return {e.mix(start.first, end.first), e.mix(start.second, end.second)};
        }

        // 2辺上の端点をA,Bとする。前の弦から次の弦までAをsだけ進めると、
        // 面積一定の条件によりBの進みは s*h1 / ((1-s)*h0+s*h1) となる。
        // h0,h1はそれぞれのAと、Bの載る辺から作る三角形の面積の2倍。
        // 二等分線が辺と重なることはないのでh0,h1は正。r=s/(1-s)の二次式では
        // 定数項と二次の係数が異符号になり、正の根がちょうど1個ある。
        std::pair<BoundaryPoint, BoundaryPoint> between(const Event &e, const Event &f, Point p,
                                                        Real left, Real right) const
        {
            const auto a = v[e.i], b = v[e.j], c = v[next(e.i)], d = v[next(e.j)];
            const auto [x, y] = e.chord();
            const auto [z, w] = f.chord();
            const Real x0 = x.ratio, y0 = y.ratio;
            const Real x1 = e.i == f.i ? z.ratio : 1, y1 = e.j == f.j ? w.ratio : 1;
            const Real ha = std::abs(Turn(a, b, d)), hc = std::abs(Turn(c, b, d));
            const Real h0 = std::lerp(ha, hc, x0), h1 = std::lerp(ha, hc, x1);
            const Real ab = Turn(p, a, b), ad = Turn(p, a, d), cb = Turn(p, c, b), cd = Turn(p, c, d);
            const auto cross = [&](Real u, Real t)
            {
                return std::lerp(std::lerp(ab, cb, u), std::lerp(ad, cd, u), t);
            };
            const Real a2 = h1 * right, a0 = h0 * left;
            const Real a1 = h1 * cross(x0, y1) + h0 * cross(x1, y0);
            const auto root = std::sqrt(a1 * a1 - 4 * a0 * a2);
            const auto q = -(a1 + std::copysign(root, a1)) / 2;
            const auto r = q * a2 > 0 ? q / a2 : a0 / q;
            const auto s = r / (1 + r), t = r * h1 / (h0 + r * h1);
            return {{e.i, std::lerp(x0, x1, s)}, {e.j, std::lerp(y0, y1, t)}};
        }

        // 弦の方向と2辺の単位方向ベクトルの差が直交するところで長さは最小。
        // 端点から反対の辺への距離の積は一定なので、支持直線の交点を求めずに済む。
        void shorten(const Event &e, Vector from, Vector to, Real &minimum) const
        {
            const auto a = v[e.i], b = v[e.j], c = v[next(e.i)], d = v[next(e.j)];
            const auto u = Subtract(c, a), w = Subtract(d, b);
            const auto lu = Norm(u), lw = Norm(w);
            const Real dot = u.first * w.first + u.second * w.second;
            Vector axis{u.first / lu - w.first / lw, u.second / lu - w.second / lw};
            if (dot > 0)
            {
                axis = {u.second / lu + w.second / lw, -u.first / lu - w.first / lw};
            }
            const auto projection = [&](Vector x) { return x.first * axis.first + x.second * axis.second; };
            if (projection(from) * projection(to) > 0)
            {
                return;
            }
            const auto twice_sine = dot > 0 ? 2.0L * std::abs(Det(u, w)) / (lu * lw * Norm(axis)) : Norm(axis);
            const auto h = Turn(a, c, b), k = Turn(b, d, a);
            const auto first = e.second ? e.mix(h, Turn(a, c, d)) : static_cast<Real>(h);
            const auto second = e.second ? static_cast<Real>(k) : e.mix(k, Turn(b, d, c));
            const auto length = 2 * std::sqrt(std::abs(first * second) / (lu * lw)) / twice_sine;
            minimum = std::min(minimum, length);
        }
    };

    std::shared_ptr<const Data> data_;

    const std::vector<Event> &Events() const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (!data_)
        {
            throw std::logic_error("PolygonAreaBisectors: moved-from object");
        }
#endif
        return data_->events;
    }
};
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
