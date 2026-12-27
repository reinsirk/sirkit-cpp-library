// SPDX-License-Identifier: CC0-1.0
#include "../../../Geometry/Euclidean_MST_3D.cpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <random>
#include <span>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace
{
using Point = sirkit::EuclideanMstPoint3D;
using Key = std::tuple<std::uint64_t, std::size_t, std::size_t>;

std::uint64_t distance_squared(Point a, Point b)
{
    const auto square = [](std::int64_t x)
    {
        const auto v = static_cast<std::uint64_t>(x < 0 ? -x : x);
        return v * v;
    };
    return square(a.x - b.x) + square(a.y - b.y) + square(a.z - b.z);
}

// 全組の距離を直接比較するPrim法。キーが一意なので、選ぶ順序が変わっても木は同じ。
std::vector<Key> prim(const std::vector<Point> &points)
{
    const std::size_t n = points.size();
    if (!n)
    {
        return {};
    }
    std::vector<Key> result;
    std::vector<Key> cost(n, Key{std::numeric_limits<std::uint64_t>::max(), n, n});
    std::vector<bool> used(n);
    std::size_t u = 0;
    for (std::size_t step = 1; step < n; ++step)
    {
        used[u] = true;
        std::size_t next = n;
        for (std::size_t v = 0; v < n; ++v)
        {
            if (used[v])
            {
                continue;
            }
            Key edge{distance_squared(points[u], points[v]), std::min(u, v), std::max(u, v)};
            cost[v] = std::min(cost[v], edge);
            if (next == n || cost[v] < cost[next])
            {
                next = v;
            }
        }
        result.push_back(cost[next]);
        u = next;
    }
    std::sort(result.begin(), result.end());
    return result;
}

void check_tree(const std::vector<Point> &points, const std::vector<Key> &expected)
{
    const auto tree = sirkit::euclidean_mst_3d(std::span<const Point>(points));
    assert(tree.size() == expected.size());
    for (std::size_t i = 0; i < tree.size(); ++i)
    {
        const auto [a, b, d] = tree[i];
        assert(a < b && b < points.size());
        assert(d == distance_squared(points[a], points[b]));
        assert(std::tie(d, a, b) == expected[i]);
    }
}

void check(const std::vector<Point> &points)
{
    check_tree(points, prim(points));
}

void boundaries()
{
    constexpr std::int64_t k = 1'000'000'000;
    check({});
    check({{k, -k, 0}});
    check({{k, -k, 0}, {k, -k, 0}});
    check_tree({{-k, k, -k}, {k, -k, k}}, {{12'000'000'000'000'000'000ULL, 0, 1}});
    // 長い2辺の距離の二乗の差は1。浮動小数点で比べると同じ値になり得る。
    check({{-k, 0, 0}, {k, 1, 0}, {k, 0, 0}});
    std::vector<Point> distant{{-k, 0, 0}, {k, 1, 0}, {k, 0, 0}};
    for (int i = 1; i < 100; ++i)
    {
        distant.push_back({k, i % 5, i});
    }
    check(distant);
    check({{1, 2, 3}, {-3, 5, 0}, {1, 2, 3}, {-3, 5, 0}, {1, 2, 3}});
    struct CustomPoint
    {
        int x;
        unsigned y;
        std::uint64_t z;
    };
    const CustomPoint custom[]{{-1, 2, 1}, {1, 5, 5}};
    assert(sirkit::euclidean_mst_3d(custom)[0].distance_squared == 29);
#ifndef SKIP_RUNTIME_CHECKS
    const auto reject = [](const auto &point)
    {
        try
        {
            (void)sirkit::euclidean_mst_3d(std::array{point});
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    };
    reject(Point{k + 1, 0, 0});
    reject(Point{0, -k - 1, 0});
    reject(Point{0, 0, std::numeric_limits<std::int64_t>::min()});
    reject(Point{std::numeric_limits<std::int64_t>::max(), 0, 0});
    reject(CustomPoint{0, 0, std::numeric_limits<std::uint64_t>::max()});
#endif
}

void small_and_medium()
{
    // 葉の大きさとPrim法への切り替えの前後を、ソート済み・逆順の両方で確認する。
    for (int n : {31, 32, 33, 47, 48, 49, 191, 192, 193, 255, 256, 257})
    {
        std::vector<Point> p;
        for (int i = 0; i < n; ++i)
        {
            p.push_back({i, i % 3, i % 7});
        }
        check(p);
        std::reverse(p.begin(), p.end());
        check(p);
    }
    std::vector<Point> repeated(33, Point{0, 0, 0});
    for (int i = 0; i < 12; ++i)
    {
        repeated[i] = {i, i % 5, i % 7};
    }
    check(repeated);
    for (int mask = 0; mask < 256; ++mask)
    {
        std::vector<Point> cube;
        for (int i = 0; i < 8; ++i)
        {
            if ((mask >> i) & 1)
            {
                cube.push_back({i & 1, (i >> 1) & 1, i >> 2});
            }
        }
        check(cube);
    }
    std::mt19937 rng(912813);
    for (int trial = 0; trial < 400; ++trial)
    {
        const int n = trial < 100 ? trial : static_cast<int>(rng() % 123);
        const auto coord = [&]() -> std::int64_t
        {
            const std::int64_t scale = trial % 2 == 0 ? 1'000'000'000 : 2;
            return rng() % (2 * scale + 1) - scale;
        };
        std::vector<Point> p;
        for (int i = 0; i < n; ++i)
        {
            p.push_back({coord(), coord(), trial % 5 ? coord() : 0});
        }
        check(p);
        std::shuffle(p.begin(), p.end(), rng);
        check(p);
    }
    std::vector<Point> elongated, clusters;
    for (int i = 0; i < 1301; ++i)
    {
        elongated.push_back({i % 3, i % 5, (i - 650) * 1'500'000});
        const int offset = ((i % 13) - 6) * 100'000'000;
        clusters.push_back({offset + i % 17, -offset + i % 37, i % 79});
    }
    check(clusters);
    const auto expected = prim(elongated);
    std::array axes{0, 1, 2};
    do
    {
        std::vector<Point> transformed;
        for (const auto &[x, y, z] : elongated)
        {
            const std::array p{x, y, z};
            transformed.push_back({p[axes[0]], -p[axes[1]], p[axes[2]]});
        }
        check_tree(transformed, expected);
    } while (std::next_permutation(axes.begin(), axes.end()));
}

void grid_and_distant_circle()
{
    // 密な格子に比べて円弧の直方体が大きく、格子側から1点ずつ探すと候補を絞りにくい。
    for (int layers : {1, 8})
    {
        std::vector<Point> points;
        const int half = layers == 1 ? 8 : 4;
        for (int x = -half; x < half; ++x)
        {
            for (int y = -half; y < half; ++y)
            {
                for (int z = 0; z < layers; ++z)
                {
                    points.push_back({x, y, z - layers / 2});
                }
            }
        }
        for (int i = 0; i < 512; ++i)
        {
            const auto angle = std::numbers::pi * i / 256;
            const auto x = std::cos(angle), y = std::sin(angle);
            points.push_back({std::llround((layers == 1 ? 1'000'000'000 : 600'000'000) * x),
                              std::llround(1'000'000'000 * y),
                              std::llround((layers == 1 ? 0 : 800'000'000) * x)});
        }
        check(points);
        std::reverse(points.begin(), points.end());
        check(points);
    }
}

void large()
{
    constexpr std::size_t n = 100'000;
    std::vector<Point> points(n, Point{3, -1, 7});
    const auto star = sirkit::euclidean_mst_3d(std::span<const Point>(points));
    assert(star.size() == n - 1);
    for (std::size_t i = 1; i < n; ++i)
    {
        assert(star[i - 1].from == 0 && star[i - 1].to == i && star[i - 1].distance_squared == 0);
        const auto t = static_cast<std::int64_t>(i);
        points[i] = {3 - t, -1 + 2 * t, 7 + 3 * t};
    }
    const auto path = sirkit::euclidean_mst_3d(std::span<const Point>(points));
    assert(path.size() == n - 1);
    for (std::size_t i = 1; i < n; ++i)
    {
        assert(path[i - 1].from == i - 1 && path[i - 1].to == i && path[i - 1].distance_squared == 14);
    }

    // 立方格子では各点を、距離1の隣接点のうち最小番号の点へ結ぶと辞書順で最小になる。
    constexpr std::size_t k = 32;
    points.clear();
    std::vector<Key> edges;
    for (std::size_t i = 0; i < k * k * k; ++i)
    {
        points.push_back({static_cast<int>(i % k), static_cast<int>(i / k % k), static_cast<int>(i / (k * k))});
        if (i)
        {
            const auto step = i >= k * k ? k * k : i >= k ? k : 1;
            edges.emplace_back(1, i - step, i);
        }
    }
    std::sort(edges.begin(), edges.end());
    check_tree(points, edges);
}
} // namespace

int main()
{
    boundaries();
    small_and_medium();
    grid_and_distant_circle();
    large();
}
