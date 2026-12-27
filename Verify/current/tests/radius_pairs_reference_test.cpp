// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_RADIUS_PAIRS_DEFINED
#include "../../../Geometry/Radius_Pairs.cpp"
#endif
#ifndef SIRKIT_GEO_POINT_DEFINED
#include "../../../Geometry/Point.cpp"
#endif
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using sirkit::geo::for_each_radius_pair;
using sirkit::geo::radius_pairs;
using I = std::int64_t;
using U = std::uint64_t;
using Point = std::pair<I, I>;
using Points = std::vector<Point>;
using Answer = std::vector<std::pair<std::size_t, std::size_t>>;
constexpr auto kMin = std::numeric_limits<I>::min();
constexpr auto kMax = std::numeric_limits<I>::max();

// 2^16進の筆算を使う独立した判定。最大で129ビットの和まで比較できる。
using Digits = std::array<U, 9>;

void add_square(Digits &digits, U x)
{
    for (int i = 0; i < 4; ++i)
    {
        for (int j = 0; j < 4; ++j)
        {
            digits[8 - i - j] += ((x >> (16 * i)) & 65535) * ((x >> (16 * j)) & 65535);
        }
    }
    for (int i = 8; i > 0; --i)
    {
        digits[i - 1] += digits[i] >> 16;
        digits[i] &= 65535;
    }
}

U difference(I a, I b)
{
    if (a < b)
    {
        std::swap(a, b);
    }
    return static_cast<U>(a) - static_cast<U>(b);
}

Answer reference(const Points &points, I radius)
{
    Answer out;
    Digits limit{};
    add_square(limit, radius);
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        for (std::size_t j = i + 1; j < points.size(); ++j)
        {
            Digits d{};
            add_square(d, difference(points[i].first, points[j].first));
            add_square(d, difference(points[i].second, points[j].second));
            if (d <= limit)
            {
                out.emplace_back(i, j);
            }
        }
    }
    return out;
}

void check(const Points &a, I r)
{
    const auto expected = reference(a, r);
    assert(radius_pairs(a, r) == expected);
    Answer pairs;
    const auto collect = [&](std::size_t i, std::size_t j)
    {
        assert(i < j && j < a.size());
        pairs.emplace_back(i, j);
        return true;
    };
    assert(for_each_radius_pair(a, r, collect));
    std::sort(pairs.begin(), pairs.end());
    assert(pairs == expected);
    std::size_t seen = 0;
    const auto stop = [&](auto, auto)
    {
        ++seen;
        return false;
    };
    assert(for_each_radius_pair(a, r, stop) == expected.empty());
    assert(seen == (expected.empty() ? 0u : 1u));
}

void inputs()
{
    check({}, 0);
    check({{0, 0}}, kMax);
    check({{0, 0}, {0, 0}, {3, 4}, {-4, -3}}, 0);
    check({{-5, 0}, {0, -5}, {0, 0}, {3, 4}, {-4, 3}, {3, 5}}, 5);
    check({{5, 0}, {3, 0}, {1, 1}, {2, 1}, {-1, 1}, {4, 2}, {1, -2}}, 1);
    const std::array<sirkit::geo::PointI, 4> points{{{3, 4}, {0, 0}, {0, -1}, {3, 4}}};
    const Answer expected{{0, 1}, {0, 3}, {1, 2}, {1, 3}};
    assert(radius_pairs(points, 5) == expected);
    assert(radius_pairs(std::span(points), 5) == expected);
    const std::array<int, 2> raw[]{{3, 4}, {0, 0}, {0, -1}, {3, 4}};
    assert(radius_pairs(raw, 5) == expected);
    const std::vector<std::pair<int, std::uint32_t>> mixed{{-2, 1}, {3, 1}, {0, 3}};
    assert(radius_pairs(mixed, 4) == Answer({{0, 2}, {1, 2}}));
    for (const auto radius : {-1, -3})
    {
        try
        {
            radius_pairs(Points{}, radius);
            assert(false);
        }
        catch (const std::invalid_argument &)
        {
        }
    }
}

void boundaries()
{
    const I t = kMax / 5;
    const Points a{{kMin, kMin}, {kMin, kMax}, {kMax, kMin}, {kMax, kMax}, {0, 0}, {0, kMin}, {-1, -1}, {-1, 0}, {kMax, 0}, {kMin + 1, kMin + 1}, {kMax - 1, kMax}, {kMax, kMax - 1}, {kMax, kMax}, {0, -1}, {3 * t, 4 * t}, {3 * t, 4 * t + 1}, {kMin + 3 * t, kMin + 4 * t}};
    for (I r : std::array<I, 12>{0, 1, 2, 3, 5, 65535, I{1} << 32, I{1} << 62, 5 * t - 1, 5 * t, kMax - 1, kMax})
    {
        check(a, r);
    }
    for (int shift = 0; shift <= 62; ++shift)
    {
        const I x = I{1} << shift;
        const Points b{{-x, -x}, {-1, -x}, {0, x}, {x - 1, -1}, {x, 0}, {1, 1}, {x + 1, x}};
        check(b, x - 1);
        check(b, x);
        check(b, x + 1);
    }
}

void callbacks()
{
    const Points dense(100000, {7, 9});
    int count = 0;
    auto visit = [left = std::make_unique<int>(3), &count](auto i, auto j)
    {
        assert(i < j);
        ++count;
        return --*left != 0;
    };
    assert(!for_each_radius_pair(dense, 0, std::move(visit)));
    assert(count == 3);
    assert(!for_each_radius_pair(Points{{-1, 0}, {0, 0}}, 1, [](auto, auto)
                                 {
                                     return false;
                                 }));
    assert(!for_each_radius_pair(Points{{100, 0}, {0, 0}, {0, 1}}, 1, [](auto, auto)
                                 {
                                     return false;
                                 }));
    assert(!for_each_radius_pair(Points{{100, 0}, {-1, 0}, {0, 0}}, 1, [](auto, auto)
                                 {
                                     return false;
                                 }));
    count = 0;
    assert(for_each_radius_pair(Points{{0, 1}, {0, 2}, {1, 1}}, 5, [&](auto, auto)
                                {
                                    ++count;
                                }));
    assert(count == 3);
    try
    {
        for_each_radius_pair(dense, 10, [](auto, auto)
                             {
                                 throw std::runtime_error("stop");
                             });
        assert(false);
    }
    catch (const std::runtime_error &)
    {
    }
}

void random_cases()
{
    std::mt19937_64 rng(2343226);
    for (int trial = 0; trial < 700; ++trial)
    {
        Points a(rng() % 39);
        for (auto &[x, y] : a)
        {
            if (trial % 3 == 0)
            {
                x = static_cast<I>(rng());
                y = static_cast<I>(rng());
            }
            else
            {
                x = static_cast<I>(rng() % 17) - 8;
                y = static_cast<I>(rng() % 17) - 8;
            }
        }
        const auto radius = trial % 3 == 0 ? static_cast<I>(rng() >> 1) : static_cast<I>(rng() % 12);
        check(a, radius);
    }
}

void sorting()
{
    // 答えが2組だけで、列挙順が辞書順と逆になる。
    Points a{{100000, 0}, {500, 0}, {500, 0}, {-500, 0}, {-500, 0}};
    for (int i = 0; i < 64; ++i)
    {
        a.emplace_back(i, i);
    }
    check(a, 0);

    // 全ビットにわたる座標を並べ替える。重複座標は2個ずつだけにする。
    std::mt19937_64 rng(234);
    for (const std::size_t n : {256, 257, 258, 2048, 2049, 2050, 4097})
    {
        Points points;
        std::vector<std::size_t> labels(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            labels[i] = i;
        }
        std::shuffle(labels.begin(), labels.end(), rng);
        std::vector<std::size_t> position(n);
        const auto r = static_cast<I>(n % 2);
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto id = labels[i];
            // x座標は異なる組同士で少なくとも8離れる。
            const auto x = id % 4 < 2 ? kMin + static_cast<I>(8 * (id / 4)) : kMax - static_cast<I>(8 * (id / 4));
            const auto y = static_cast<I>(U{0xf123456789abcdef} * (id / 2));
            points.emplace_back(x, y);
            position[id] = i;
        }
        Answer expected;
        for (std::size_t i = 1; i < n; i += 2)
        {
            expected.push_back(std::minmax(position[i - 1], position[i]));
        }
        std::sort(expected.begin(), expected.end());
        assert(radius_pairs(points, r) == expected);
    }

    // 帯番号の下位8ビットだけが異なる。基数ソートの1回目で並べ替えが終わる。
    Points line;
    Answer neighbors;
    for (std::size_t i = 0; i < 512; ++i)
    {
        line.emplace_back(i % 256, 0);
        if (i < 256)
        {
            neighbors.emplace_back(i, i + 256);
        }
    }
    assert(radius_pairs(line, 0) == neighbors);
    for (auto &[x, y] : line)
    {
        std::swap(x, y);
    }
    assert(radius_pairs(line, 0) == neighbors);

    // 複数の帯で高さを並べ替える。各帯の内部でも座標が等しい点だけが組になる。
    Points columns;
    for (I x : {-100, 0, 100})
    {
        for (I y = -200; y < 200; ++y)
        {
            columns.emplace_back(x, y * 4);
            columns.emplace_back(x, y * 4);
        }
    }
    std::shuffle(columns.begin(), columns.end(), rng);
    Answer expected;
    std::vector<std::size_t> seen(1200, columns.size());
    for (std::size_t i = 0; i < columns.size(); ++i)
    {
        const auto [x, y] = columns[i];
        auto &pos = seen[(x / 100 + 1) * 400 + (y / 4 + 200)];
        if (pos == columns.size())
        {
            pos = i;
        }
        else
        {
            expected.emplace_back(pos, i);
        }
    }
    std::sort(expected.begin(), expected.end());
    assert(radius_pairs(columns, 0) == expected);
}

void many_pairs()
{
    check(Points(173, {kMax, kMin}), 0);
    Points grid;
    for (I x = -9; x <= 9; ++x)
    {
        for (I y = -9; y <= 9; ++y)
        {
            grid.emplace_back(x, y);
        }
    }
    std::mt19937_64 rng(3235);
    std::shuffle(grid.begin(), grid.end(), rng);
    check(grid, 3);
    Points sparse;
    for (I i = 0; i < 2051; ++i)
    {
        sparse.emplace_back(7 * i, 0);
    }
    assert(radius_pairs(sparse, 6).empty());
}
} // namespace

int main()
{
    inputs();
    boundaries();
    callbacks();
    random_cases();
    many_pairs();
    sorting();
}
