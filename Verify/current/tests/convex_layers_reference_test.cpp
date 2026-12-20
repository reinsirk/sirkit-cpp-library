// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_CONVEX_LAYERS_DEFINED
#include "../../../Geometry/Convex_Layers.cpp"
#endif
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Point = std::pair<std::int64_t, std::int64_t>;
using Points = std::vector<Point>;

std::vector<std::size_t> reference_layers(const Points &points)
{
    std::vector<std::size_t> layer(points.size());
    for (std::size_t current = 1; std::ranges::find(layer, 0) != layer.end(); ++current)
    {
        // 任意の2点を通る直線を試し、残りの点が片側にしかなければその両点は境界上にある。
        std::vector<bool> boundary(points.size());
        bool distinct = false;
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            if (layer[i] != 0)
            {
                continue;
            }
            for (std::size_t j = 0; j < i; ++j)
            {
                if (layer[j] != 0 || points[i] == points[j])
                {
                    continue;
                }
                distinct = true;
                const auto [u, v] = points[i];
                const auto [x, y] = points[j];
                bool positive = false, negative = false;
                for (std::size_t k = 0; k < points.size(); ++k)
                {
                    if (layer[k] == 0)
                    {
                        const auto [a, b] = points[k];
                        const auto side = (x - u) * (b - v) - (y - v) * (a - u);
                        positive |= side > 0;
                        negative |= side < 0;
                    }
                }
                if (!positive || !negative)
                {
                    boundary[i] = true;
                    boundary[j] = true;
                }
            }
        }
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            if (layer[i] == 0 && (boundary[i] || !distinct))
            {
                layer[i] = current;
            }
        }
    }
    return layer;
}

void compare(const Points &points)
{
    assert(sirkit::convex_layers(points) == reference_layers(points));
}
} // namespace

int main()
{
    // 残った右側だけで鎖を列挙できる。大きな入力向けの添字型でも同じ結果を確認する。
    const auto limit = std::numeric_limits<std::uint32_t>::max() / 2;
    for (auto count : {limit, limit + 1})
    {
        sirkit::detail::with_layer_index(count, [&]<class Index>()
        {
            assert(sizeof(Index) == (count == limit ? sizeof(std::uint32_t) : sizeof(std::size_t)));
            const Points points{{0, 0}, {1, 1}, {2, 0}, {3, 0}};
            sirkit::detail::ConvexLayerHull<Index> hull(points);
            const std::vector<std::size_t> removed{0, 1}, layers{1, 1, 0, 0};
            hull.Erase(removed, layers, 1);
            std::vector<std::size_t> boundary;
            hull.Boundary(boundary);
            assert((boundary == std::vector<std::size_t>{2, 3}));
        });
    }
    compare({{0,0}, {0,6}, {6,0}, {6,6}, {3,6}, {3,0}, {1,1}, {1,5}, {5,1}, {5,5}, {3,3}});
    compare({});
    compare({{0, 0}});
    compare({{1, 1}, {1, 1}, {1, 1}});
    compare({{0, 0}, {0, 1}, {0, 2}, {1, 1}, {2, 1}, {3, 1}});
    compare({{4, 4}, {4, 0}, {0, 4}, {0, 0}, {2, 0}, {4, 2}, {2, 4}, {0, 2}, {2, 2}});
    compare({{0, 0}, {1, 2}, {0, 2}, {1, 1}, {0, 1}, {0, 0}, {0, 1}, {1, 0}});
    // 10ビットの桁境界をまたぐ座標と、上位の桁だけが異なる内点を混ぜる。
    compare({{0, 0}, {0, 8192}, {8192, 0}, {8192, 8192}, {1023, 1024}, {1024, 1023},
             {1024, 1024}, {1024, 1024}, {2048, 1024}, {2048, 2048}, {3072, 3072}});
    // 同じ x の縦線上で接点が重なり、両側の接点が同時に消える。
    Points columns;
    for (int x = -4; x <= 4; ++x)
    {
        for (int y = -6; y <= 6; ++y)
        {
            columns.emplace_back(x, y);
        }
    }
    compare(columns);

    constexpr auto hi = std::numeric_limits<std::int64_t>::max();
    constexpr auto lo = std::numeric_limits<std::int64_t>::min();
    compare({{hi, lo}, {hi, lo + 1'000'000}, {hi - 1'000'000, lo}, {hi - 1'000'000, lo + 1'000'000}, {hi - 500'000, lo + 500'000}});

    bool threw = false;
    try
    {
        (void)sirkit::convex_layers(Points{{lo, 0}, {hi, 0}});
    }
    catch (const std::overflow_error &)
    {
        threw = true;
    }
    assert(threw);

    for (unsigned mask = 0; mask < (1U << 9); ++mask)
    {
        Points points;
        for (int i = 0; i < 9; ++i)
        {
            if (mask & (1U << i))
            {
                points.emplace_back(i / 3, i % 3);
            }
        }
        compare(points);
    }

    std::mt19937 random(6742);
    for (int trial = 0; trial < 5000; ++trial)
    {
        Points points(random() % 39);
        const unsigned scale_x = trial % 4 == 0 ? 3 : (trial % 4 == 1 ? 49 : 1'000'001);
        const unsigned scale_y = trial % 5 == 0 ? 3 : (trial % 5 == 1 ? 49 : 1'000'001);
        for (auto &[x, y] : points)
        {
            x = random() % scale_x;
            y = random() % scale_y;
        }
        compare(points);
    }

    // 外側を削るたびに左右の部分木が偏る。不完全な木と同一点の重複も含める。
    Points skewed;
    for (int i = 1; i <= 32; ++i)
    {
        skewed.insert(skewed.end(), {{-i, 0}, {i, i}, {i, -i}, {i, -i}});
        compare(skewed);
    }

    Points diamonds, vertical;
    std::vector<std::size_t> expected;
    for (std::size_t depth = 0; depth < 50'000; ++depth)
    {
        const auto radius = static_cast<std::int64_t>(50'000 - depth);
        diamonds.insert(diamonds.end(), {{radius, 0}, {0, radius}, {-radius, 0}, {0, -radius}});
        expected.insert(expected.end(), 4, depth + 1);
    }
    assert(sirkit::convex_layers(diamonds) == expected);
    for (std::int64_t i = 0; i < 200'000; ++i)
    {
        vertical.emplace_back(9, i);
    }
    assert(sirkit::convex_layers(vertical) == std::vector<std::size_t>(vertical.size(), 1));
}
