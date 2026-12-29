// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_ORTHOGONAL_RANGE_INDEX_DEFINED
#include "../../../DataStructure/Orthogonal_Range_Index.cpp"
#endif
#include <algorithm>
#include <bit>
#include <cassert>
#include <cstdint>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Index = sirkit::OrthogonalRangeIndex;
using Box = Index::Box;
using I = std::int64_t;
using U = std::uint64_t;
using P = Index::Point;
using Points = std::vector<P>;
constexpr I low = std::numeric_limits<I>::min(), high = std::numeric_limits<I>::max();
constexpr auto bad = std::numeric_limits<std::size_t>::max();
U delta(I u, I v)
{
    return static_cast<U>(std::max(u, v)) - static_cast<U>(std::min(u, v));
}

void check(const Index &index, const Points &points, Box b, P center, bool all)
{
    assert(index.size() == points.size() && index.empty() == points.empty());
    std::vector<std::pair<I, int>> order;
    std::vector<U> radii;
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const auto [x, y] = points[i];
        if (b.x_min <= x && x <= b.x_max && b.y_min <= y && y <= b.y_max)
        {
            order.emplace_back(x, i);
        }
        radii.push_back(std::max(delta(x, center.first), delta(y, center.second)));
    }
    std::sort(order.begin(), order.end());
    std::sort(radii.begin(), radii.end());
    assert(index.count(b) == order.size());
    for (std::size_t k = 0; k < order.size(); ++k)
    {
        if (all || !k || k + 1 == order.size() || k == order.size() / 2)
        {
            assert(index.kth_x(b, k) == order[k].second);
        }
    }
    assert(!index.kth_x(b, order.size()) && !index.kth_x(b, bad));
    for (std::size_t k = 0; k < radii.size(); ++k)
    {
        if (all || !k || k + 1 == radii.size() || k == radii.size() / 2)
        {
            assert(index.kth_linf_distance(center, k) == radii[k]);
        }
    }
    assert(!index.kth_linf_distance(center, radii.size()) && !index.kth_linf_distance(center, bad));
}
void small()
{
    const Points points{{-1, 1}, {0, 0}, {-1, -1}, {1, 0}, {1, 0}, {0, 1}, {0, -1}};
    const Index index(points);
    for (I a = -2; a <= 2; ++a)
    {
        for (I b = -2; b <= 2; ++b)
        {
            for (I c = -2; c <= 2; ++c)
            {
                for (I d = -2; d <= 2; ++d)
                {
                    check(index, points, {a, b, c, d}, {b, c}, true);
                }
            }
        }
    }
}
void boundary()
{
    const Points points{{low, high}, {high, high}, {low, low}, {-1, 0}, {0, 1}, {high, low}, {high, low}};
    Index base(points), copy(base), fresh;
    fresh = std::move(base);
    check(base, {}, {}, {0, 0}, true);
    base = fresh;
    fresh = Index{};
    for (P p : points)
    {
        for (P q : points)
        {
            check(base, points, {p.first, q.first, p.second, q.second}, q, true);
            check(copy, points, {}, p, true);
        }
    }
    Index moved(std::move(copy));
    check(copy, {}, {}, {high, high}, true);
    check(moved, points, {}, {low, high}, true);
    auto &alias = moved;
    moved = std::move(alias);
    check(moved, points, {}, {0, 0}, true);
    try
    {
        sirkit::detail::check_orthogonal_range_size(static_cast<std::size_t>(std::numeric_limits<int>::max()) + 1);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
}
void coordinate_widths()
{
    // 度数表にできる上限の前後。末尾の点で初めて幅が決まる。
    for (I width : {127, 128, 129})
    {
        Points points{{low, high}};
        for (I i = 1; i < 63; ++i)
        {
            points.emplace_back(low + (19 * i) % width, high - (37 * i) % width);
        }
        points.emplace_back(low + width, high - width);
        const Index index(points);
        const Box box{low + 1, low + width - 1, high - width, high - 1};
        check(index, points, box, {low + width / 2, high - width / 2}, true);
        check(index, points, {}, {high, low}, true);
    }
    // 座標幅の広い軸で、最初の区画だけを検索する。
    for (int distinct : {15, 16, 17})
    {
        Points points(64, {1LL << 30, 1LL << 30});
        for (int i = 0; i < distinct; ++i)
        {
            points[i] = {i * 64, i * 32};
        }
        check(Index(points), points, {1, 900, 20, 1000}, {700, 114}, true);
    }
}
void monotone()
{
    Index index;
    for (int sign : {1, -1})
    {
        Points points;
        for (int i = 0; i < 65; ++i)
        {
            points.emplace_back(i / 3, sign * (i / 5));
        }
        for (int step = 0; step < 2; ++step)
        {
            index = Index(points);
            check(index, points, {2, 12, -6, 6}, {9, 5}, true);
            check(index, points, {0, 2, 8, 12}, {0, 0}, true);
            check(index, points, {low, high, -6, 6}, {low, high}, true);
            // 最後の点だけで y の単調性を崩す。
            points.back().second = 0;
        }
    }
}
void repeated_coordinates()
{
    // 空行・空列を加えると6列8行。表の要素数と点数が等しい場合も調べる。
    Index copy;
    for (int n : {47, 48, 49})
    {
        Points points;
        for (int i = 0; i < n; ++i)
        {
            points.emplace_back(high - i % 5, low + i % 7);
        }
        const Index source(points);
        copy = source;
        Index index(std::move(copy));
        check(copy, {}, {}, {0, 0}, true);
        check(index, points, {high - 3, high, low + 1, low + 4}, {high - 2, low + 3}, true);
        check(index, points, {high, high - 1, low, low}, {low, high}, true);
        check(index, points, {high - 4, high, 0, high}, {high, low}, true);
        check(source, points, {}, {0, 0}, true);
    }
}
void projected_distances()
{
    for (I step : {I{1}, I{1} << 48})
    {
        Points points;
        for (I i = -128; i <= 128; ++i)
        {
            points.emplace_back(i * step, (i * i) % 5);
        }
        for (int axis = 0; axis < 2; ++axis)
        {
            const Index index(points);
            for (P center : Points{{0, 0}, {19, 0}, {-19, 0}, {0, 19}, {0, -19}, {low, 1}, {high, 1}, {1, low}, {1, high}})
            {
                check(index, points, {-52, 50, -61, 56}, center, true);
            }
            for (auto &[x, y] : points)
            {
                std::swap(x, y);
            }
        }
    }
}
}
int main()
{
    small();
    boundary();
    coordinate_widths();
    monotone();
    repeated_coordinates();
    projected_distances();
    std::mt19937_64 rng(324233);
    for (int i = 0; i < 180; ++i)
    {
        auto coord = [&]() -> I
        {
            if (i % 4 == 0)
            {
                return std::bit_cast<I>(rng());
            }
            if (i % 4 == 1)
            {
                return static_cast<I>(rng() % 10000000) - 100;
            }
            if (i % 4 == 2)
            {
                return static_cast<I>(rng() % 13) - 7;
            }
            return 5;
        };
        Points points(i == 179 ? 2049 : rng() % 100);
        for (auto &p : points)
        {
            p = {coord(), coord()};
        }
        if (i % 8 == 0)
        {
            std::sort(points.rbegin(), points.rend());
        }
        const Index index(points);
        for (int j = 0; j < 31; ++j)
        {
            Box b{coord(), coord(), coord(), coord()};
            if (j % 3)
            {
                if (b.x_min > b.x_max)
                {
                    std::swap(b.x_min, b.x_max);
                }
                if (b.y_min > b.y_max)
                {
                    std::swap(b.y_min, b.y_max);
                }
            }
            check(index, points, b, {coord(), coord()}, points.size() < 12);
        }
    }
    const Points wide{{low, 1}, {high, 1}};
    check(Index(wide), wide, {low, high - 1, 0, 2}, {0, 1}, true);
    Points extreme(33, {high, low});
    extreme.back() = {low, high};
    check(Index(extreme), extreme, {low, high - 1, low, high}, {low, high}, true);
    const Points flat{{7, 1}, {2, 1}, {4, 1}, {1, 1}};
    check(Index(flat), flat, {2, 5}, {2, 1}, true);
}
