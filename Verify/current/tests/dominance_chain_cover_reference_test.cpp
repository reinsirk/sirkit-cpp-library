// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Dominance_Chain_Cover.cpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Point = std::pair<int, int>;
using sirkit::dominance_chain_certificate;
using sirkit::minimum_dominance_chain_count;

template <class XLess = std::less<>, class YLess = std::less<>>
void check(const std::vector<Point> &points, bool strict_x, bool strict_y, XLess x_less = {}, YLess y_less = {})
{
    const auto before = [&](std::size_t i, std::size_t j)
    {
        const auto [x, y] = points[i];
        const auto [u, v] = points[j];
        return (strict_x ? x_less(x, u) : !x_less(u, x)) && (strict_y ? y_less(y, v) : !y_less(v, y));
    };
    const auto n = points.size();
    assert(n <= 10);
    const unsigned limit = 1U << n;
    std::vector<bool> is_chain(limit, true);
    std::size_t width = 0;
    std::vector<std::size_t> minimum(limit, n);
    minimum[0] = 0;

    // 全部分集合の各点対を調べる。最小分割数は、最下位の1を含む列を1本ずつ取り除いて求める。
    for (unsigned mask = 1; mask < limit; ++mask)
    {
        bool independent = true;
        for (unsigned a = mask; a; a &= a - 1)
        {
            for (unsigned b = a & (a - 1); b; b &= b - 1)
            {
                const int i = std::countr_zero(a), j = std::countr_zero(b);
                if (before(i, j) || before(j, i))
                {
                    independent = false;
                }
                else
                {
                    is_chain[mask] = false;
                }
            }
        }
        if (independent)
        {
            width = std::max(width, static_cast<std::size_t>(std::popcount(mask)));
        }
        const unsigned rest = mask & (mask - 1);
        for (unsigned left = rest;; left = (left - 1) & rest)
        {
            if (is_chain[mask ^ left])
            {
                minimum[mask] = std::min(minimum[mask], minimum[left] + 1);
            }
            if (!left)
            {
                break;
            }
        }
    }

    const auto original = points;
    const auto count = minimum_dominance_chain_count(points, strict_x, strict_y, x_less, y_less);
    const auto [chains, antichain] = dominance_chain_certificate(points, strict_x, strict_y, x_less, y_less);
    assert(original == points);
    assert(count == minimum.back() && chains.size() == count);
    assert(antichain.size() == width && width == count);

    std::vector<bool> used(n);
    for (const auto &chain : chains)
    {
        assert(!chain.empty());
        for (std::size_t j = 0; j < chain.size(); ++j)
        {
            const auto i = chain[j];
            assert(i < n && !used[i]);
            used[i] = true;
            if (j > 0)
            {
                assert(before(chain[j - 1], i));
            }
        }
    }
    assert(std::ranges::find(used, false) == used.end());
    for (const auto i : antichain)
    {
        assert(i < n && used[i]);
        used[i] = false;
        for (const auto j : antichain)
        {
            assert(i == j || (j < n && !before(i, j)));
        }
    }
}

void all_orders(const std::vector<Point> &points)
{
    for (bool sx : {false, true})
    {
        for (bool sy : {false, true})
        {
            check(points, sx, sy);
        }
    }
}

void small_cases()
{
    // 2×2の格子上の長さ5までの点列。点の重複も入力順も区別する。
    for (unsigned n = 0; n <= 5; ++n)
    {
        for (unsigned mask = 0; mask < (1U << (2 * n)); ++mask)
        {
            std::vector<Point> points(n);
            unsigned code = mask;
            for (auto &[x, y] : points)
            {
                x = code & 1U;
                y = (code >> 1) & 1U;
                code >>= 2;
            }
            all_orders(points);
        }
    }
    std::mt19937 random(457);
    for (unsigned test = 0; test < 240; ++test)
    {
        std::vector<Point> points(6 + test % 4);
        for (auto &[x, y] : points)
        {
            x = static_cast<int>(random() % 7) - 3;
            y = static_cast<int>(random() % 7) - 3;
        }
        all_orders(points);
        check(points, test & 1, test & 2, std::greater<>{}, std::less<>{});
        const auto by_abs = [](int a, int b)
        {
            return std::abs(a) < std::abs(b);
        };
        check(points, test & 1, test & 2, by_abs, std::greater<>{});
    }
    constexpr int kMin = std::numeric_limits<int>::min(), kMax = std::numeric_limits<int>::max();
    all_orders({{kMin, kMax}, {kMax, kMin}, {kMin, kMin}, {kMax, kMax}, {kMin, kMax}});
}

void coordinates()
{
    constexpr auto kInf = std::numeric_limits<double>::infinity();
    const std::pair<double, double> pairs[] = {{0.0, 0.0}, {-kInf, kInf}, {kInf, -kInf}, {-0.0, 0.0}};
    assert(minimum_dominance_chain_count(pairs) == 3);
    assert(dominance_chain_certificate(std::span(pairs), true).chains.size() == 4);

    struct Key
    {
        int value;
        explicit Key(int x) : value(x)
        {
        }
        Key(const Key &) = delete;
        bool operator<(const Key &other) const
        {
            return value < other.value;
        }
    };
    struct Item
    {
        Key first;
        std::uint64_t second;
    };
    const Item items[] = {{Key(1), 7}, {Key(1), UINT64_MAX}, {Key(0), 7}};
    assert(minimum_dominance_chain_count(items) == 1);
    const auto proof = dominance_chain_certificate(items);
    assert((proof.chains == std::vector<std::vector<std::size_t>>{{2, 0, 1}}));
    assert(proof.antichain.size() == 1);
    const auto owned = dominance_chain_certificate(std::vector<Point>{{1, 1}, {0, 2}});
    assert(owned.chains.size() == 2 && owned.antichain.size() == 2);

#ifndef SKIP_RUNTIME_CHECKS
    constexpr auto kNan = std::numeric_limits<double>::quiet_NaN();
    for (auto invalid : {std::pair{kNan, 0.0}, std::pair{0.0, kNan}})
    {
        const std::array bad{std::pair{0.0, 1.0}, invalid};
        try
        {
            (void)minimum_dominance_chain_count(bad);
            assert(false);
        }
        catch (const std::invalid_argument &)
        {
        }
        try
        {
            (void)dominance_chain_certificate(bad);
            assert(false);
        }
        catch (const std::invalid_argument &)
        {
        }
    }
#endif
}

template <class Points>
void compare_with_general_order(const Points &points)
{
    // 同じ比較順を指定して、添字を整列する一般の処理と本数を照合する。
    const auto answer = minimum_dominance_chain_count(points, false, false, std::ranges::less{}, std::ranges::less{});
    assert(minimum_dominance_chain_count(points) == answer);
    assert(dominance_chain_certificate(points).antichain.size() == answer);
}

void integer_cases()
{
    std::mt19937 rng(141457);
    for (std::size_t n : {63, 64, 65, 895, 896, 897, 2047, 2048, 2049, 4096})
    {
        std::vector<std::pair<std::int32_t, std::uint32_t>> points(n);
        for (auto &[x, y] : points)
        {
            x = static_cast<std::int32_t>(rng());
            y = rng();
        }
        points.front() = {std::numeric_limits<std::int32_t>::min(), UINT32_MAX};
        points.back() = {std::numeric_limits<std::int32_t>::max(), 0};
        compare_with_general_order(points);
    }

    std::vector<std::pair<std::uint16_t, std::int8_t>> small(3000);
    for (auto &[x, y] : small)
    {
        x = static_cast<std::uint16_t>(rng() % 3);
        y = static_cast<std::int8_t>(rng());
    }
    compare_with_general_order(small);

    std::vector<Point> points(4096);
    for (auto &[x, y] : points)
    {
        x = static_cast<int>(rng() % 256);
        y = x;
    }
    compare_with_general_order(points);
    for (auto &p : points)
    {
        p.second = -5;
    }
    compare_with_general_order(points);
    std::sort(points.rbegin(), points.rend());
    compare_with_general_order(points);

    // 負と非負をまたぎ、xの幅が1～3バイトで収まる境界の前後。両軸で重複も作る。
    for (int width : {1, 255, 256, 257, 65535, 65536, 65537, 16777215, 16777216, 16777217})
    {
        const int left = -(width + 1) / 2;
        for (auto &[x, y] : points)
        {
            x = left + static_cast<int>(rng() % (width + 1));
            y = static_cast<int>(rng() % 7) - 3;
        }
        points.front() = {left, 1};
        points.back() = {left + width, -3};
        compare_with_general_order(points);
    }

    // 最小のxを引くとかえって中間2桁に変化が生じる分布。
    for (auto &[x, y] : points)
    {
        x = (1 + static_cast<int>(rng() % 127)) * (1 << 24) + static_cast<int>(rng() % 256);
        y = static_cast<int>(rng());
    }
    points.front() = {255, 0};
    compare_with_general_order(points);

    // yの下位1～3桁が全点で同じ。xが一定ならyの有効な桁だけを使う。
    for (int bytes : {1, 2, 3})
    {
        for (auto &[x, y] : points)
        {
            x = bytes == 3 ? 0 : static_cast<int>(rng());
            y = (static_cast<int>(rng()) % 128) * (1 << (8 * bytes)) + 51;
        }
        compare_with_general_order(points);
    }

    // 両軸とも符号なしで上限付近の値を使う。
    std::vector<std::pair<std::uint32_t, std::uint32_t>> high(3000);
    for (auto &[x, y] : high)
    {
        x = UINT32_MAX - 65500 - rng() % 256;
        y = UINT32_MAX - rng() % 256;
    }
    compare_with_general_order(high);

    // 先頭までの移動、局所的な移動幅の境界、その直後で整列方法が切り替わる場合。
    for (int width : {1, 23, 24, 25, 26, 63, 4000})
    {
        for (int i = 0; i < static_cast<int>(points.size()); ++i)
        {
            points[i] = {i, i % 7};
        }
        std::swap(points[0], points[1]);
        std::swap(points[50], points[50 + width]);
        compare_with_general_order(points);
    }
}

void large_cases()
{
    constexpr std::size_t kSize = 300'000;
    std::vector<Point> points(kSize, {2, 3});
    assert(minimum_dominance_chain_count(points) == 1);
    assert(minimum_dominance_chain_count(points, true, false) == kSize);
    for (int i = 0; i < static_cast<int>(kSize); ++i)
    {
        points[i] = {i, -i};
    }
    assert(minimum_dominance_chain_count(points) == kSize);
    points.resize(20'000);
    const auto [chains, antichain] = dominance_chain_certificate(points);
    assert(chains.size() == points.size() && antichain.size() == points.size());
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        assert(chains[i].size() == 1 && chains[i].front() == i && antichain[i] == i);
    }
}
}

int main()
{
    small_cases();
    coordinates();
    integer_cases();
    large_cases();
}
