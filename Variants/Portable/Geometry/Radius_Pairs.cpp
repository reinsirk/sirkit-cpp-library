// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Geometry/Radius_Pairs.cpp
// 参考（格子分割と候補数の評価）: https://atcoder.jp/contests/abc234/editorial/3235
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/radius_pairs.md
//
// API一覧
// geo::for_each_radius_pair(points,radius,visit): ユークリッド距離がradius以下の添字対(i,j)をi<jで1回ずつvisitに渡す。
// 添字は0始まり、列挙順は未規定。visit(i,j)の戻り値はvoidかbool。falseで列挙を打ち切ってfalseを返す。完走ならtrue。
// geo::radius_pairs(points,radius): 全対を辞書順のstd::vector<std::pair<std::size_t,std::size_t>>で返す。
// pointsはstd::sizeで点数が分かり、各点を2整数に構造化束縛できる列。geo::PointI、std::pair、std::arrayなど。
// 各座標の型は値域がstd::int64_tに収まる整数型。重複点も別々に数える。半径は非負のstd::int64_t。負なら常にinvalid_argument。
// n点、該当する組がm個。各点の読み取りとvisitがO(1)なら、固定長整数でO(n+m+1)時間、O(n+1)領域。
// 辞書順の場合も同じ時間。領域は結果を含めてO(n+m+1)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <numeric>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RADIUS_PAIRS_DEFINED
#define SIRKIT_RADIUS_PAIRS_DEFINED

namespace detail
{
struct RadiusPairSearch
{
    using Coord = std::uint64_t;

    struct Point
    {
        Coord x, y;
        std::size_t id;
    };

    // 符号ビットを反転し、座標の大小と距離を保ったまま0始まりにする。
    template <std::integral T>
    static Coord offset(T x) noexcept
    {
        static_assert(std::numeric_limits<T>::digits <= std::numeric_limits<std::int64_t>::digits);
        return static_cast<Coord>(x) ^ (Coord{1} << 63);
    }

    static Coord distance(Coord a, Coord b) noexcept
    {
        return a > b ? a - b : b - a;
    }

#if defined(__SIZEOF_INT128__) && !defined(GEO_DISABLE_INT128) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
    using Square = __uint128_t;
    static Square square(Coord x) noexcept
    {
        return static_cast<Square>(x) * x;
    }

    static bool inside(Coord dx, Coord dy, Square limit) noexcept
    {
        return square(dx) + square(dy) <= limit;
    }
#else
    struct Square
    {
        Coord high, low;
    };

    // x = a*2^32 + b とし、x^2 = a^2*2^64 + ab*2^33 + b^2 を2語で表す。
    static Square square(Coord x) noexcept
    {
        const Coord a = x >> 32, b = static_cast<std::uint32_t>(x);
        const Coord cross = a * b, bottom = b * b;
        const Coord low = bottom + (cross << 33);
        return {a * a + (cross >> 31) + (low < bottom), low};
    }

    static bool inside(Coord dx, Coord dy, Square limit) noexcept
    {
        const auto x = square(dx), y = square(dy);
        const Coord low = x.low + y.low;
        const Coord high = x.high + y.high + (low < x.low);
        return high < limit.high || (high == limit.high && low <= limit.low);
    }
#endif

    Coord radius;
    Square limit;

    // dyは呼び出し側で半径以下と確認済み。dxも絞れば二乗和は127ビット以内。
    template <class Visit>
    bool test(const Point &a, const Point &b, Coord dy, Visit &visit) const
    {
        const auto dx = distance(a.x, b.x);
        if (dx > radius || !inside(dx, dy, limit))
        {
            return true;
        }
        const auto i = std::min(a.id, b.id), j = std::max(a.id, b.id);
        if constexpr (std::same_as<decltype(visit(i, j)), void>)
        {
            visit(i, j);
            return true;
        }
        else
        {
            static_assert(std::same_as<decltype(visit(i, j)), bool>);
            return visit(i, j);
        }
    }

    // 小さい列は比較ソート、大きい列は変化する桁だけを読む安定な基数ソート。
    template <class Key>
    static void sort_by(std::span<Point> a, std::vector<Point> &work, Key key)
    {
        const auto less = [key](const Point &p, const Point &q)
        {
            return key(p) < key(q);
        };
        if (std::is_sorted(a.begin(), a.end(), less))
        {
            return;
        }
        if (a.size() < 256)
        {
            std::sort(a.begin(), a.end(), less);
            return;
        }
        if (work.size() < a.size())
        {
            work.resize(a.size());
        }

        Coord variable = 0;
        const auto base = key(a.front());
        for (const auto &p : a)
        {
            variable |= base ^ key(p);
        }
        // 整列済みなら既に戻っているので、少なくとも1ビットは異なる。
        auto src = a, dest = std::span(work).first(a.size());
        do
        {
            constexpr Coord kMask = 255;
            const auto skip = std::countr_zero(variable);
            std::array<std::size_t, kMask + 1> next{};
            for (const auto &p : src)
            {
                ++next[(key(p) >> skip) & kMask];
            }
            std::exclusive_scan(next.begin(), next.end(), next.begin(), std::size_t{0});
            for (const auto &p : src)
            {
                dest[next[(key(p) >> skip) & kMask]++] = p;
            }
            std::swap(src, dest);
            variable &= ~(kMask << skip);
        } while (variable != 0);
        if (src.data() != a.data())
        {
            std::copy(src.begin(), src.end(), a.begin());
        }
    }

    static std::size_t end_of_band(const std::vector<Point> &a, std::size_t l, int shift) noexcept
    {
        const auto band = a[l].x >> shift;
        auto r = l + 1;
        while (r < a.size() && (a[r].x >> shift) == band)
        {
            ++r;
        }
        return r;
    }

    static void arrange(std::vector<Point> &a, int shift)
    {
        std::vector<Point> work;
        sort_by(a, work, [shift](const Point &p)
                {
                    return p.x >> shift;
                });
        for (std::size_t l = 0; l < a.size();)
        {
            const auto r = end_of_band(a, l, shift);
            if (r - l > 1)
            {
                sort_by(std::span(a).subspan(l, r - l), work, [](const Point &p)
                        {
                            return p.y;
                        });
            }
            l = r;
        }
    }

    template <class Points, class Visit>
    bool run(const Points &points, Visit &visit) const
    {
        std::vector<Point> a;
        a.reserve(std::size(points) - 1);
        Point first{};
        std::size_t index = 0;
        for (const auto &[x, y] : points)
        {
            const Point p{offset(x), offset(y), index++};
            if (p.id == 0)
            {
                first = p;
            }
            else
            {
                a.push_back(p);
            }
        }

        // 最初の点と組になるものは並べ替え前に列挙し、早期終了できるようにする。
        for (const auto &p : a)
        {
            const auto dy = distance(first.y, p.y);
            if (dy <= radius && !test(first, p, dy, visit))
            {
                return false;
            }
        }

        // 幅は半径より大きい最小の2のべき。半径0なら幅1。シフト数は0以上63以下。
        const auto shift = std::bit_width(radius);
        arrange(a, shift);

        std::size_t previous = 0;
        for (std::size_t l = 0; l < a.size();)
        {
            const auto band = a[l].x >> shift;
            const auto r = end_of_band(a, l, shift);
            // 同じ帯では後ろの点だけ、隣の帯では左の帯だけを調べる。
            const bool adjacent = l != 0 && radius != 0 && band - (a[l - 1].x >> shift) == 1;
            auto low = adjacent ? previous : l;
            for (auto i = l; i < r; ++i)
            {
                for (auto j = i + 1; j < r && a[j].y - a[i].y <= radius; ++j)
                {
                    if (!test(a[i], a[j], a[j].y - a[i].y, visit))
                    {
                        return false;
                    }
                }

                // 今の点より下で、さらに半径より離れた点は以後も候補にならない。
                while (low < l && a[low].y < a[i].y && a[i].y - a[low].y > radius)
                {
                    ++low;
                }
                for (auto j = low; j < l; ++j)
                {
                    const auto dy = distance(a[i].y, a[j].y);
                    if (dy > radius)
                    {
                        break;
                    }
                    if (!test(a[i], a[j], dy, visit))
                    {
                        return false;
                    }
                }
            }
            previous = l;
            l = r;
        }
        return true;
    }
};

inline void sort_radius_pairs(std::vector<std::pair<std::size_t, std::size_t>> &pairs, std::size_t n)
{
    if (std::is_sorted(pairs.begin(), pairs.end()))
    {
        return;
    }
    if (pairs.size() < 512)
    {
        std::sort(pairs.begin(), pairs.end());
        return;
    }

    // (i,j)をj別にまとめる。各組のiだけを保存し、jの小さい順に書き戻す。
    std::vector<std::size_t> next(n), end(n);
    for (auto [i, j] : pairs)
    {
        ++next[i];
        ++end[j];
    }
    std::exclusive_scan(next.begin(), next.end(), next.begin(), std::size_t{0});
    std::exclusive_scan(end.begin(), end.end(), end.begin(), std::size_t{0});
    std::vector<std::size_t> first(pairs.size());
    for (auto [i, j] : pairs)
    {
        first[end[j]++] = i;
    }
    for (std::size_t j = 0, p = 0; j < n; ++j)
    {
        while (p < end[j])
        {
            const auto i = first[p++];
            pairs[next[i]++] = {i, j};
        }
    }
}
} // namespace detail

namespace geo
{
template <class Points, class Visit>
bool for_each_radius_pair(const Points &points, std::int64_t radius, Visit &&visit)
{
    if (radius < 0)
    {
        throw std::invalid_argument("for_each_radius_pair: negative radius");
    }
    if (std::size(points) < 2)
    {
        return true;
    }
    const auto r = static_cast<std::uint64_t>(radius);
    const detail::RadiusPairSearch search{r, detail::RadiusPairSearch::square(r)};
    return search.run(points, visit);
}

template <class Points>
std::vector<std::pair<std::size_t, std::size_t>> radius_pairs(const Points &points, std::int64_t radius)
{
    std::vector<std::pair<std::size_t, std::size_t>> result;
    const auto collect = [&](std::size_t i, std::size_t j)
    {
        result.emplace_back(i, j);
    };
    geo::for_each_radius_pair(points, radius, collect);
    detail::sort_radius_pairs(result, std::size(points));
    return result;
}
} // namespace geo

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
