// SPDX-License-Identifier: CC0-1.0
#include "../../../Geometry/Static_Cuboid_Sum.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

namespace
{
using Point = sirkit::StaticCuboidSumPoint;
using Query = sirkit::StaticCuboidSumQuery;

std::int64_t direct(const std::vector<Point> &points, const Query &query)
{
    std::uint64_t result = 0;
    for (const auto &point : points)
    {
        const std::array coordinates{point.x, point.y, point.z};
        bool inside = true;
        for (int d = 0; d < 3; ++d)
        {
            inside &= query.lower[d] <= coordinates[d] && coordinates[d] < query.upper[d];
        }
        if (inside)
        {
            result += static_cast<std::uint64_t>(point.weight);
        }
    }
    return static_cast<std::int64_t>(result);
}

void check(const std::vector<Point> &points, const std::vector<Query> &queries)
{
    const auto actual = sirkit::static_cuboid_sum(points, queries);
    assert(actual.size() == queries.size());
    for (std::size_t i = 0; i < queries.size(); ++i)
    {
        assert(actual[i] == direct(points, queries[i]));
    }
}
}

int main()
{
    constexpr auto kLo = std::numeric_limits<std::int64_t>::min();
    constexpr auto kHi = std::numeric_limits<std::int64_t>::max();
    check({}, {});
    check({}, {{{-3, 4, -3}, {1, 5, 3}}});
    check({{1, 3, -5, -3}}, {{{0, 2, -5}, {1, 2, 5}}});
    check({{kLo, -1, kLo, kHi}, {kLo, -1, kLo, kHi}, {kHi, 2, -1, 800}, {kLo + 1, -1, kLo + 1, 20}, {0, 0, 0, kLo}},
          {{{kLo, kLo, kLo}, {kHi, kHi, kHi}}, {{kLo, -1, kLo}, {kLo + 1, 0, kLo + 1}}, {{kLo + 1, -2, kLo}, {kLo + 2, 20, kHi}}, {{0, 0, 0}, {1, 1, 1}}});
#ifndef SKIP_RUNTIME_CHECKS
    for (int d = 0; d < 3; ++d)
    {
        Query query{{1, 1, 1}, {3, 3, 3}};
        query.upper[d] = 0;
        bool caught = false;
        try
        {
            const std::array invalid{query};
            static_cast<void>(sirkit::static_cuboid_sum({}, invalid));
        }
        catch (const std::invalid_argument &)
        {
            caught = true;
        }
        assert(caught);
    }
#endif
    std::mt19937 random(51721);
    const auto draw = [&](int radius) -> std::int64_t
    {
        return static_cast<int>(random() % (2 * radius + 1)) - radius;
    };
    for (int trial = 0; trial < 650; ++trial)
    {
        std::vector<Point> points(1 + random() % 36);
        for (auto &point : points)
        {
            point = {draw(8), draw(8), draw(8), draw(10)};
        }
        std::vector<Query> queries(1 + random() % 31);
        for (auto &query : queries)
        {
            for (int d = 0; d < 3; ++d)
            {
                const auto a = draw(9), b = draw(9);
                query.lower[d] = std::min(a, b);
                query.upper[d] = std::max(a, b);
            }
        }
        check(points, queries);
    }
    // 全点が総和に寄与する場合、範囲外か重み 0 の点しかない場合。
    const Query all{{kLo, kLo, kLo}, {kHi, kHi, kHi}};
    check(std::vector<Point>(64, {1, 1, 1, 0}), std::vector<Query>(33, all));
    check(std::vector<Point>(64, {1, 1, 1, kLo}), std::vector<Query>(33, all));

    // x の下端が全点の手前にあるときは、上端の照会だけで済む。
    // 同じ境界を繰り返して、等しい座標の点が一緒に含まれることも確かめる。
    {
        std::vector<Point> points;
        std::vector<Query> boxes;
        for (int i = 0; i < 129; ++i)
        {
            points.push_back({i / 2, i / 3, i, (i % 3 ? 1 : -2)});
            boxes.push_back({{0, 0, 0}, {i / 2, i / 3, i}});
        }
        check(points, boxes);
        for (auto &p : points)
        {
            p.y = 128 - p.y;
        }
        check(points, boxes);
        // 参照する y がごく小さい場合にも、次の集計の前に更新した箇所を消す。
        for (auto &p : points)
        {
            p.y = p.z;
        }
        for (int i = 0; i < 129; ++i)
        {
            boxes[i] = {{i % 7, 0, i % 11}, {41 + i % 9, 1 + i % 3, 120}};
        }
        boxes.push_back(all);
        check(points, boxes);
    }

    {
        // 同じ点を重複させ、重みの和が途中で符号付き 64 ビットを超えるようにする。
        std::vector<Point> points;
        for (int i = 0; i < 180; ++i)
        {
            points.push_back({kLo + i, i - 90, kLo + i, i % 2 ? kHi : kLo});
            points.push_back({kHi - 1 - i, i - 90, kHi - 1 - i, 2});
        }
        points.insert(points.end(), {{kLo, -90, kLo, 10}, {kHi, 0, 0, 1}, {0, kHi, 0, 1}, {0, 0, kHi, 1}, {0, 0, 0, 0}});
        std::vector<Query> boxes{all, {{kLo, kLo, kLo}, {kHi, kHi, kLo + 1}}, {{-1, -2, -3}, {1, 2, 3}}, {{0, -120, kLo}, {kHi, 120, kHi}}, {{kLo, 100, kLo}, {kHi, 101, kHi}}, {{kLo, -300, kLo}, {kHi, -101, kHi}}, {{kLo, -2, -3}, {kHi, 2, 3}}, {{kLo, 42, kLo}, {kHi, 100, kHi}}};
        for (int i = 0; i < 128; ++i)
        {
            boxes.push_back({{kLo + i, -i, kLo + i}, {kHi - i, i, kHi - i}});
            boxes.push_back({{kLo, -i, kHi - 128}, {kLo + 128, i, kHi}});
        }
        check(points, boxes);
        std::vector<Query> clipped(40, {{-8, -9, -10}, {8, 9, 10}});
        points.insert(points.end(), {{-9, 0, 0, 5}, {0, -10, 0, 6}, {0, 0, -11, 7}, {0, 0, 0, 1}});
        check(points, clipped);
    }
    // 比較ソートと上位桁での振り分けの境界、64 ビット全体にまたがる負の座標。
    std::mt19937_64 bits(10609);
    const auto wide = [&]
    {
        return static_cast<std::int64_t>(bits());
    };
    for (int n : {4095, 4096, 4097})
    {
        std::vector<Point> points(n);
        for (auto &p : points)
        {
            p = {wide(), wide(), wide(), wide()};
        }
        std::vector<Query> boxes{all};
        for (int i = 0; i < 64; ++i)
        {
            Query box{};
            for (int j = 0; j < 3; ++j)
            {
                const auto a = wide(), b = wide();
                box.lower[j] = std::min(a, b);
                box.upper[j] = std::max(a, b);
            }
            boxes.push_back(box);
        }
        check(points, boxes);
    }
    {
        std::vector<Point> points;
        for (int i = -32; i < 32; ++i)
        {
            points.push_back({i, i, i, i == 0 ? 3 : -1});
        }
        std::vector<Query> boxes;
        for (int i = 0; i < 4100; ++i)
        {
            const auto y = static_cast<std::int64_t>(bits() % 40) - 20;
            boxes.push_back({{-27, y - 5, -25}, {25, y + 5, 25}});
        }
        boxes.push_back(all);
        check(points, boxes);
    }
}
