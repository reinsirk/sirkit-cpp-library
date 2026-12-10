// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_RECTANGLE_SUM_TEST_SOURCE
#define SIRKIT_RECTANGLE_SUM_TEST_SOURCE "../../../Geometry/Rectangle_Sum.cpp"
#endif
#include SIRKIT_RECTANGLE_SUM_TEST_SOURCE
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <span>
#include <stdexcept>
#include <vector>

namespace
{
using Point = sirkit::RectangleSumPoint;
using Query = sirkit::RectangleSumQuery;

std::vector<std::int64_t> Direct(std::span<const Point> points, std::span<const Query> queries)
{
    std::vector<std::int64_t> sums;
    for (const auto &query : queries)
    {
        std::int64_t sum = 0;
        for (const auto &[x, y, weight] : points)
        {
            if (query.left <= x && x < query.right && query.bottom <= y && y < query.top)
            {
                sum += weight;
            }
        }
        sums.push_back(sum);
    }
    return sums;
}

template <class Exception, class Operation>
bool Throws(Operation operation)
{
    try
    {
        operation();
    }
    catch (const Exception &)
    {
        return true;
    }
    return false;
}
} // namespace

int main()
{
    assert(sirkit::rectangle_sum({}, {}).empty());
    const std::array queries{Query{0, 0, 1, 1}, Query{0, 1, 1, 2}, Query{1, 0, 1, 1}, Query{0, 1, 1, 1}};
    assert(sirkit::rectangle_sum({}, queries) == std::vector<std::int64_t>(queries.size()));

    constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    const std::array extreme_points{Point{kMin, kMin, 3}, Point{kMin, kMin, -5}, Point{kMax, kMin, 17},
                                    Point{kMin, kMax, 19}, Point{kMax - 1, kMax - 1, 7}, Point{-1, -1, -4}};
    const std::array extreme_queries{Query{kMin, kMin, kMax, kMax}, Query{kMin, kMin, kMin + 1, kMin + 1},
                                     Query{kMax - 1, kMax - 1, kMax, kMax}, Query{-1, -1, 0, 0},
                                     Query{0, -1, 1, 0}, Query{-1, 0, 0, 1}, Query{kMax, 0, kMax, 1}};
    assert((sirkit::rectangle_sum(extreme_points, extreme_queries) ==
            std::vector<std::int64_t>{1, -2, 7, -4, 0, 0, 0}));

    const std::array wide_weights{Point{0, 0, kMax}, Point{1, 0, kMax}, Point{2, 0, kMin}, Point{3, 0, -kMax}};
    const std::array weight_queries{Query{0, 0, 4, 1}, Query{0, 0, 2, 1}, Query{1, 0, 3, 1}, Query{2, 0, 3, 1},
                                    Query{1, 0, 2, 1}, Query{9, 0, 10, 1}};
    assert((sirkit::rectangle_sum(wide_weights, weight_queries) ==
            std::vector<std::int64_t>{-1, -2, -1, kMin, kMax, 0}));

    std::mt19937_64 random(172601);
    for (int i = 0; i < 500; ++i)
    {
        const auto n = random() % 47, q = random() % 53;
        const auto coordinate = [&random]()
        {
            return static_cast<std::int64_t>(random() % 23) - 11;
        };
        std::vector<Point> points;
        std::vector<Query> rectangles;
        for (std::size_t j = 0; j < n; ++j)
        {
            const auto weight = static_cast<std::int64_t>(random() % 2'000'000'001) - 1'000'000'000;
            points.push_back({coordinate(), coordinate(), weight});
        }
        for (std::size_t j = 0; j < q; ++j)
        {
            const auto a = coordinate(), b = coordinate(), c = coordinate(), d = coordinate();
            rectangles.push_back({std::min(a, c), std::min(b, d), std::max(a, c), std::max(b, d)});
        }
        assert(sirkit::rectangle_sum(points, rectangles) == Direct(points, rectangles));
    }

    // Exercise the radix sort and bucketed coordinate lookup with narrow and full-width spans.
    for (bool wide : {false, true})
    {
        std::vector<Point> points;
        constexpr int n = 4096;
        for (int i = 0; i < n; ++i)
        {
            const auto y = !wide ? i - n :
                (i < n / 2 ? kMin + 1 + i : kMax - n + i - 1);
            const auto x = !wide ? n - i : (i % 2 == 0 ? kMin + 1 + i : kMax - i);
            points.push_back({x, y, i % 7 - 3});
        }
        std::shuffle(points.begin(), points.end(), random);
        std::vector<Query> rectangles{
            {kMin, kMin, kMax, kMax}, {kMin, kMin + 1, kMax, -n}, {kMin, -n, kMax, 0},
            {kMin, kMax - n, kMax, kMax}};
        for (int i = 0; i < n / 2; ++i)
        {
            const auto top = points[i].y + 1;
            rectangles.push_back({kMin, kMin, points[i].x, top});
        }
        assert(sirkit::rectangle_sum(points, rectangles) == Direct(points, rectangles));
        std::ranges::sort(points, {}, &Point::y);
        assert(sirkit::rectangle_sum(points, rectangles) == Direct(points, rectangles));
    }

    std::vector<Point> compact_points(4096);
    for (int i = 0; i < 4096; ++i)
    {
        compact_points[i] = {4095 - i, i, 2};
    }
    for (const Query query : {Query{0, 0, 4096, 4096}, Query{kMin, 0, 4096, 4096},
                              Query{0, 0, kMax, 4096}, Query{0, kMin, 4096, 4096},
                              Query{0, 0, 4096, kMax}})
    {
        const std::array one{query};
        assert(sirkit::rectangle_sum(compact_points, one) == Direct(compact_points, one));
    }
    compact_points.front().y = kMax - 1;
    assert(sirkit::rectangle_sum(compact_points, extreme_queries) == Direct(compact_points, extreme_queries));
    const auto compact_limit = static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max());
    assert(sirkit::detail::CanCompactRectangleCounts(compact_limit, compact_limit));
    assert(!sirkit::detail::CanCompactRectangleCounts(compact_limit + 1, 1));
    assert(!sirkit::detail::CanCompactRectangleCounts(4096, compact_limit + 1));

#ifndef SKIP_RUNTIME_CHECKS
    assert(Throws<std::invalid_argument>([]
                                         {
                                             sirkit::rectangle_sum({}, std::array{Query{2, 0, 1, 0}});
                                         }));
    assert(Throws<std::invalid_argument>([]
                                         {
                                             sirkit::rectangle_sum({}, std::array{Query{0, 2, 1, 1}});
                                         }));
#endif
    assert(sirkit::detail::CheckedRectangleSumEventCount(3, 7) == 6);
    assert(Throws<std::length_error>([]
                                     {
                                         const auto capacity = std::numeric_limits<std::size_t>::max();
                                         sirkit::detail::CheckedRectangleSumEventCount(capacity / 2 + 1, capacity);
                                     }));
}
