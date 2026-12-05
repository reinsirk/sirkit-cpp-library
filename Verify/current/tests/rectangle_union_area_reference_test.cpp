// SPDX-License-Identifier: CC0-1.0
#include "../../../Geometry/Rectangle_Union_Area.cpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <random>
#include <vector>

namespace
{
void check_large_inputs()
{
    using sirkit::AreaRectangle;
    for (const std::size_t n : {1023, 1024, 2047, 2048})
    {
        std::vector<AreaRectangle> boundary(n, {0, 0, 1, 1});
        assert(sirkit::rectangle_union_area(boundary) == 1);
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto start = static_cast<std::int64_t>(n - i) * 2;
            boundary[i] = {start, start, start + 1, start + 1};
        }
        assert(sirkit::rectangle_union_area(boundary) == n);
    }
    constexpr std::size_t count = 8192;
    const AreaRectangle common{0, 0, 2, 3};
    std::vector<AreaRectangle> rectangles(count, common);
    assert(sirkit::rectangle_union_area(rectangles) == 6);
    rectangles[1] = {-1, 0, 0, 1};
    rectangles[2] = {0, 2, 1, 4};
    assert(sirkit::rectangle_union_area(rectangles) == 8);
    for (std::size_t i = 0; i < count / 2; ++i)
    {
        rectangles[i] = {-3, -4, -1, -1};
    }
    assert(sirkit::rectangle_union_area(rectangles) == 12);

    // サンプルに含まれる長方形だけが重なり、全体ではほとんど省けない。
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto x = static_cast<std::int64_t>(i) * 256 + 256;
        rectangles[i] = i % 64 == 0 ? common : AreaRectangle{x, 0, x + 1, 3};
    }
    assert(sirkit::rectangle_union_area(rectangles) == 6 + (count - 128) * 3);

    // 符号をまたぎ、途中のバイトがすべて同じ座標を逆順で渡す。
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto y = (static_cast<std::int64_t>(count / 2) - static_cast<std::int64_t>(i)) * 65536;
        rectangles[i] = {0, y, 2, y + 256};
    }
    assert(sirkit::rectangle_union_area(rectangles) == count * 512);
    assert(sirkit::rectangle_union_perimeter(rectangles) == count * 516);

    std::fill(rectangles.begin(), rectangles.begin() + count / 2, AreaRectangle{0, 0, 0, 1});
    std::fill(rectangles.begin() + count / 2, rectangles.end(), AreaRectangle{0, 0, 1, 0});
    assert(sirkit::rectangle_union_area(rectangles) == 0);
#ifndef SKIP_RUNTIME_CHECKS
    std::fill(rectangles.begin(), rectangles.end(), common);
    // 省略する長方形を探す段階でも、逆転した区間を残して検査する。
    rectangles[1] = {2, 1, 1, 2};
    rectangles[2] = {1, 2, 2, 1};
    try
    {
        (void)sirkit::rectangle_union_area(rectangles);
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
#endif

    // 省略の試行回数に達しても、まだ残っている長方形を走査に渡す。
    rectangles.assign(10000, AreaRectangle{0, 0, 9, 9});
    for (std::int64_t x = 10; x < 35; ++x)
    {
        rectangles.insert(rectangles.end(), 2048, AreaRectangle{x, 0, x + 1, 1});
    }
    assert(sirkit::rectangle_union_area(rectangles) == 106);
}

void check_wide_sweep()
{
    using sirkit::AreaRectangle;
    using sirkit::detail::rectangle_union_sweep;
    constexpr std::size_t count = 8192;
    std::vector<AreaRectangle> rectangles;
    rectangles.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto y = 8 * (static_cast<std::int64_t>(i) - 4096);
        rectangles.push_back({-1, y, 3, y + 2});
    }
    std::mt19937 rng(20261205);
    std::shuffle(rectangles.begin(), rectangles.end(), rng);
    assert(sirkit::rectangle_union_area(rectangles) == count * 8);
    assert(!sirkit::detail::rectangle_sweep_uses_compact_events(count - 1));
    assert(sirkit::detail::rectangle_sweep_uses_compact_events(count));
    assert(!sirkit::detail::rectangle_sweep_uses_compact_events(std::numeric_limits<std::uint32_t>::max()));
    assert((rectangle_union_sweep<false, false, std::int32_t, std::uint32_t>(rectangles, false) == count * 8));

    // SIMD用の被覆長に収まらない座標幅でも、広い節点で同じ面積を得る。
    for (auto &rect : rectangles)
    {
        const auto y = rect.bottom * 1048576;
        rect.bottom = y;
        rect.top = y + 2;
    }
    assert(sirkit::rectangle_union_area(rectangles) == count * 8);

    constexpr auto lo = static_cast<std::int64_t>(std::numeric_limits<std::int32_t>::min());
    constexpr auto hi = static_cast<std::int64_t>(std::numeric_limits<std::int32_t>::max());
    for (const AreaRectangle rect : {AreaRectangle{lo - 1, 0, 1, 1}, {0, 0, hi + 1, 1},
                                    {0, lo - 1, 1, 1}, {0, 0, 1, hi + 1}, {1, 0, 0, 1}, {0, 1, 1, 0}})
    {
        assert(!sirkit::detail::rectangle_fits_compact_event(rect));
    }
    assert(sirkit::detail::rectangle_fits_compact_event({lo, lo, hi, hi}));

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
    if (sirkit::detail::rectangle_sweep_supports_avx2())
    {
        constexpr unsigned cells = 83;
        std::vector<std::int64_t> coordinates(cells + 1);
        for (unsigned i = 0; i < cells; ++i)
        {
            coordinates[i + 1] = coordinates[i] + i % 5 + 1;
        }
        sirkit::detail::RectangleCoverageTree32 tree(coordinates);
        std::array<unsigned, cells> cover{};
        std::vector<std::pair<unsigned, unsigned>> active;
        for (unsigned round = 0; round < 4000; ++round)
        {
            if (active.empty() || rng() % 2 == 0)
            {
                const unsigned left = rng() % cells;
                const unsigned right = left + 1 + rng() % (cells - left);
                tree.update(left, right, true);
                active.emplace_back(left, right);
                for (auto i = left; i < right; ++i)
                {
                    ++cover[i];
                }
            }
            else
            {
                const auto index = rng() % active.size();
                const auto [left, right] = active[index];
                tree.update(left, right, false);
                active[index] = active.back();
                active.pop_back();
                for (auto i = left; i < right; ++i)
                {
                    --cover[i];
                }
            }
            std::uint64_t expected = 0;
            for (unsigned i = 0; i < cells; ++i)
            {
                if (cover[i] != 0)
                {
                    expected += coordinates[i + 1] - coordinates[i];
                }
            }
            assert(tree.length() == expected);
        }
    }
#endif
}
} // namespace

int main()
{
    check_large_inputs();
    check_wide_sweep();
    constexpr auto narrow_max = std::numeric_limits<std::uint32_t>::max();
    assert(sirkit::detail::rectangle_sweep_uses_narrow_nodes(narrow_max, narrow_max));
    assert(!sirkit::detail::rectangle_sweep_uses_narrow_nodes(std::uint64_t{narrow_max} + 1, 2));
    if constexpr (std::numeric_limits<std::size_t>::max() > narrow_max)
    {
        assert(!sirkit::detail::rectangle_sweep_uses_narrow_nodes(2, std::size_t{narrow_max} + 1));
    }
    try
    {
        sirkit::detail::rectangle_area_workspace(4, 4, 15);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
    assert(sirkit::rectangle_union_area({}) == 0);
    assert(sirkit::rectangle_union_perimeter({}) == 0);
    std::mt19937 random(611);
    const auto coordinate = [&]()
    {
        return static_cast<int>(random() % 12) - 6;
    };
    for (int trial = 0; trial < 1400; ++trial)
    {
        std::vector<sirkit::AreaRectangle> rectangles;
        for (unsigned i = 0, n = random() % 40; i < n; ++i)
        {
            const auto [left, right] = std::minmax({coordinate(), coordinate()});
            const auto [bottom, top] = std::minmax({coordinate(), coordinate()});
            rectangles.push_back({left, bottom, right, top});
        }
        bool occupied[14][14]{};
        for (int x = 1; x < 13; ++x)
        {
            for (int y = 1; y < 13; ++y)
            {
                occupied[x][y] = std::ranges::any_of(rectangles, [&](auto rect)
                                                     {
                                                         const int cx = x - 7, cy = y - 7;
                                                         return rect.left <= cx && cx < rect.right && rect.bottom <= cy && cy < rect.top;
                                                     });
            }
        }
        std::uint64_t area = 0, perimeter = 0;
        for (int x = 1; x < 13; ++x)
        {
            for (int y = 1; y < 13; ++y)
            {
                if (occupied[x][y])
                {
                    ++area;
                    perimeter += !occupied[x - 1][y] + !occupied[x + 1][y] + !occupied[x][y - 1] + !occupied[x][y + 1];
                }
            }
        }
        assert(sirkit::rectangle_union_area(rectangles) == area);
        assert(sirkit::rectangle_union_perimeter(rectangles) == perimeter);
    }
    constexpr auto low = std::numeric_limits<std::int64_t>::min();
    constexpr auto high = std::numeric_limits<std::int64_t>::max();
    const sirkit::AreaRectangle strip{low, 0, high, 1}, overflow{low, 0, high, 2};
    assert(sirkit::rectangle_union_area({&strip, 1}) == std::numeric_limits<std::uint64_t>::max());
    try
    {
        sirkit::rectangle_union_area({&overflow, 1});
        assert(false);
    }
    catch (const std::overflow_error &)
    {
    }
    constexpr std::int64_t kQuarter = std::int64_t{1} << 62;
    const sirkit::AreaRectangle overflowing_area_only{0, 0, 10'000'000'000LL, 10'000'000'000LL};
    assert(sirkit::rectangle_union_perimeter({&overflowing_area_only, 1}) == 40'000'000'000ULL);
    for (const auto rect : {strip, sirkit::AreaRectangle{0, low, 1, high}, {0, 0, kQuarter, kQuarter}})
    {
        try
        {
            (void)sirkit::rectangle_union_perimeter({&rect, 1});
            assert(false);
        }
        catch (const std::overflow_error &)
        {
        }
    }
    const std::vector<sirkit::AreaRectangle> ring{{0, 0, 3, 1}, {0, 2, 3, 3}, {0, 1, 1, 2}, {2, 1, 3, 2}};
    assert(sirkit::rectangle_union_perimeter(ring) == 16);
    constexpr int kCount = 100000;
    std::vector<sirkit::AreaRectangle> large;
    large.reserve(kCount);
    for (int x = 0; x < kCount; ++x)
    {
        large.push_back({x, 0, x + 1, 2});
    }
    assert(sirkit::rectangle_union_perimeter(large) == 2 * kCount + 4);
    for (int x = 0; x < kCount; ++x)
    {
        large[x].left = 2 * x;
        large[x].right = 2 * x + 1;
    }
    assert(sirkit::rectangle_union_perimeter(large) == 6 * kCount);
#ifndef SKIP_RUNTIME_CHECKS
    for (const auto rectangle : {sirkit::AreaRectangle{1, 0, 0, 1}, {0, 1, 1, 0}})
    {
        try
        {
            sirkit::rectangle_union_area({&rectangle, 1});
            assert(false);
        }
        catch (const std::invalid_argument &)
        {
        }
        try
        {
            (void)sirkit::rectangle_union_perimeter({&rectangle, 1});
            assert(false);
        }
        catch (const std::invalid_argument &)
        {
        }
    }
#endif
}
