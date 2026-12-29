// SPDX-License-Identifier: CC0-1.0
#include "Geometry/Maximum_Weight_Window.cpp"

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
using sirkit::WeightedWindowPoint;

std::int64_t score(std::span<const WeightedWindowPoint> points, std::int64_t x, std::int64_t y, std::uint32_t width, std::uint32_t height)
{
    std::int64_t total = 0;
    for (const auto &[px, py, weight] : points)
    {
        if (x <= px && px < x + width && y <= py && py < y + height)
        {
            total += weight;
        }
    }
    return total;
}

template <class Exception, class Function>
void expect_throw(Function function)
{
    try
    {
        function();
        assert(false);
    }
    catch (const Exception &)
    {
    }
}
}

int main()
{
    using sirkit::maximum_weight_window;
    std::mt19937 random(342923);
    for (int trial = 0; trial < 1400; ++trial)
    {
        const int width = 1 + random() % 5, height = 1 + random() % 5;
        std::vector<WeightedWindowPoint> points(random() % 18);
        for (auto &[x, y, w] : points)
        {
            x = static_cast<int>(random() % 13) - 6;
            y = static_cast<int>(random() % 13) - 6;
            w = static_cast<int>(random() % 21) - 10;
        }
        const auto window = maximum_weight_window(points, width, height);
        std::int64_t largest = 0;
        for (int x = -12; x <= 7; ++x)
        {
            for (int y = -12; y <= 7; ++y)
            {
                largest = std::max(largest, score(points, x, y, width, height));
            }
        }
        assert(window.weight == largest);
        assert(score(points, window.left, window.bottom, width, height) == largest);
    }

    const auto empty = maximum_weight_window({}, 1, 1);
    assert(empty.weight == 0 && empty.left == 0 && empty.bottom == 0);
    const std::array<WeightedWindowPoint, 2> delayed{{{0, 0, -10}, {1, 0, 7}}};
    const auto after_exit = maximum_weight_window(delayed, 3, 1);
    assert(after_exit.weight == 7 && after_exit.left == 1 && after_exit.bottom == 0);
    // 負の点が入る直前に最大になる。重み0の点の境界も座標の候補。
    const std::array<WeightedWindowPoint, 3> plateau{{{0, 0, 7}, {0, 5, -10}, {10, 3, 0}}};
    const auto at_edge = maximum_weight_window(plateau, 2, 9);
    assert(at_edge.weight == 7 && at_edge.left == -1 && at_edge.bottom == -5);
    const std::array<WeightedWindowPoint, 3> positive{{{-1, 7, 5}, {2, 4, 6}, {0, 4, 7}}};
    const auto full = maximum_weight_window(positive, 4, 4);
    assert(full.weight == 18 && full.left == -1 && full.bottom == 4);
    assert(maximum_weight_window(positive, 3, 4).weight == 13);
    assert(maximum_weight_window(positive, 4, 3).weight == 13);
    const std::array<WeightedWindowPoint, 3> nonpositive{{{5, 7, 0}, {9, 3, -5}, {-6, 7, -4}}};
    const auto outside = maximum_weight_window(nonpositive, 100, 100);
    assert(outside.weight == 0 && outside.left == 10 && outside.bottom == 0);

    constexpr auto kMin = std::numeric_limits<std::int32_t>::min();
    constexpr auto kMax = std::numeric_limits<std::int32_t>::max();
    constexpr auto kLargestWidth = std::numeric_limits<std::uint32_t>::max();
    const std::array<WeightedWindowPoint, 2> extremes{{{kMin, kMin, 9}, {kMax, kMax, 12}}};
    const auto wide = maximum_weight_window(extremes, kLargestWidth, kLargestWidth);
    assert(wide.weight == 12 && wide.left == kMin + 1 && wide.bottom == kMin + 1);
    const std::array<WeightedWindowPoint, 4> simultaneous{{{0, 0, 100}, {0, 0, -100}, {2, 0, -1}, {2, 0, 1}}};
    assert(maximum_weight_window(simultaneous, 2, 1).weight == 0);
    constexpr auto kMaxWeight = std::numeric_limits<std::int64_t>::max();
    const std::array<WeightedWindowPoint, 1> heavy{{{0, 0, kMaxWeight}}};
    assert(maximum_weight_window(heavy, 1, 1).weight == kMaxWeight);
    const auto far = maximum_weight_window(heavy, kLargestWidth, kLargestWidth);
    assert(far.weight == kMaxWeight && far.left == 1LL - kLargestWidth && far.bottom == far.left);
    const std::array<WeightedWindowPoint, 5> signed_limit{{{0, 6, -2}, {0, 2, 3}, {2, 1, kMaxWeight - 12}, {2, 3, -2}, {1, 1, 5}}};
    const auto signed_best = maximum_weight_window(signed_limit, 3, 3);
    assert(signed_best.weight == kMaxWeight - 4);
    assert(score(signed_limit, signed_best.left, signed_best.bottom, 3, 3) == signed_best.weight);
    const std::array<WeightedWindowPoint, 2> excessive{{{0, 0, -kMaxWeight}, {0, 0, 1}}};
    expect_throw<std::overflow_error>([&]
                                      {
                                          (void)maximum_weight_window(excessive, 1, 1);
                                      });
    const std::array<WeightedWindowPoint, 1> unrepresentable{{{0, 0, std::numeric_limits<std::int64_t>::min()}}};
    expect_throw<std::overflow_error>([&]
                                      {
                                          (void)maximum_weight_window(unrepresentable, 1, 1);
                                      });
#ifndef SKIP_RUNTIME_CHECKS
    expect_throw<std::invalid_argument>([]
                                        {
                                            (void)maximum_weight_window({}, 0, 1);
                                        });
    expect_throw<std::invalid_argument>([]
                                        {
                                            (void)maximum_weight_window({}, 1, 0);
                                        });
#endif
    sirkit::detail::CheckWindowPointCount(std::numeric_limits<int>::max() / 2);
    expect_throw<std::length_error>([]
                                    {
                                        sirkit::detail::CheckWindowPointCount(static_cast<std::size_t>(std::numeric_limits<int>::max()) / 2 + 1);
                                    });

    std::vector<WeightedWindowPoint> diagonal;
    for (int i = 4096; i >= 0; --i)
    {
        diagonal.push_back({i, i, 4});
        diagonal.push_back({i, i, -3});
    }
    for (int side : {1, 31, 32, 33, 1023, 1024, 1025, 4097})
    {
        const auto result = maximum_weight_window(diagonal, side, side);
        assert(result.weight == side && result.left == 0 && result.bottom == 0);
    }
}
