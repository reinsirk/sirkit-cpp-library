// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/FPS_Composition.cpp"
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <vector>

namespace
{
using Polynomial = sirkit::FormalPowerSeries;
constexpr auto kMod = Polynomial::modulus();

Polynomial Naive(const Polynomial &outer, const Polynomial &inner, std::size_t precision)
{
    std::vector<std::uint32_t> result(precision);
    for (std::size_t j = outer.size(); j != 0; --j)
    {
        std::vector<std::uint32_t> next(precision);
        next[0] = outer[j - 1];
        for (std::size_t i = 0; i < precision; ++i)
        {
            for (std::size_t k = 0; k < inner.size() && i + k < precision; ++k)
            {
                next[i + k] =
                    static_cast<std::uint32_t>((next[i + k] + std::uint64_t{result[i]} * inner[k]) % kMod);
            }
        }
        result.swap(next);
    }
    return Polynomial(std::move(result));
}

void CheckInverse(const Polynomial &value, std::size_t precision)
{
    const auto inverse = sirkit::fps_compositional_inverse(value, precision);
    const Polynomial x = Polynomial{0, 1}.prefix(precision);
    assert(inverse.size() == precision);
    assert(Naive(value, inverse, precision) == x);
    assert(Naive(inverse, value, precision) == x);
}

void CheckProjection(const Polynomial &value, const Polynomial &weight, std::size_t degree, std::size_t count)
{
    auto current = weight.prefix(degree + 1).coefficients();
    const auto result = sirkit::fps_power_projection(value, weight, degree, count);
    assert(result.size() == count);
    for (std::size_t e = 0; e < count; ++e)
    {
        assert(result[e] == current[degree]);
        std::vector<std::uint32_t> next(degree + 1);
        for (std::size_t i = 0; i <= degree; ++i)
        {
            for (std::size_t j = 0; j < value.size() && i + j <= degree; ++j)
            {
                next[i + j] =
                    static_cast<std::uint32_t>((next[i + j] + std::uint64_t{current[i]} * value[j]) % kMod);
            }
        }
        current.swap(next);
    }
}
}

int main()
{
    using sirkit::fps_compose;
    using sirkit::fps_compositional_inverse;
    using sirkit::fps_power_projection;
    assert(fps_compose({1}, {1}, 0).empty());
    assert(fps_compositional_inverse({1}, 0).empty());
    assert(fps_power_projection({1}, {1}, 0, 0).empty());
    assert((fps_power_projection({2, 1}, {1, 2, 1}, 2, 4) == Polynomial{1, 4, 13, 38}));
    assert(fps_power_projection({2, 1}, {1, 2, 1}, 2, 1) == Polynomial{1});
    for (const auto precision : {63u, 64u, 65u})
    {
        const Polynomial outer(std::vector<std::uint32_t>(precision, kMod - 1));
        const Polynomial inner{0, 1, 2, 3};
        assert(fps_compose(outer, inner, precision) == Naive(outer, inner, precision));
        CheckProjection({2, 3, 4}, {1, 0, 5}, precision - 1, 5);
    }
    CheckProjection({3}, {4}, 0, 8);

    // X の次数が等間隔の場合は、重みのうち必要な剰余類だけを使える。
    CheckProjection({2, 0, 3, 0, 2}, {1, 2}, 22, 18);
    CheckProjection({3, 0, 0, 5, 0, 0, 2}, {1}, 26, 12);
    CheckProjection({0, 0, 1, 0, 1}, {2, 7, 0, 9, 1, 0, 4, 11}, 15, 12);
    CheckProjection({2, 1, 3}, Polynomial(std::vector<std::uint32_t>(1024, 2)), 1023, 79);

    CheckProjection({1, 0, 0, 1, 0, 0, 1}, {1}, 16, 64);
    CheckProjection({1, 0, 0, 1, 0, 0, 1}, {1, 0, 0, 0, 1}, 16, 64);
    CheckInverse({0, 2, 0, 3, 0, 4}, 6);
    for (std::size_t r : {1, 3, 7})
    {
        const Polynomial f(std::vector<std::uint32_t>(18, kMod - 2));
        Polynomial g(r + 2);
        g.set(r, kMod - 1);
        g.set(r + 1, kMod - 1);
        for (std::size_t n : {128 + 4 * r, 128 + 5 * r, 128 + 6 * r, 128 + 7 * r})
        {
            assert(fps_compose(f, g, n) == Naive(f, g, n));
        }
    }

    CheckInverse({0, 3, 0, 5, 0, 0, 0, 4}, 38);
    CheckInverse({0, 7, 0, 0, 0, 0, 6, 0, 0, 0, 0, 3}, 42);
    // 必要な精度が 2 の冪を少し超える場合と、外側が短い場合。
    for (std::size_t n : {10, 16, 17, 18, 20, 21, 40, 64, 67, 258, 264, 265, 272, 273})
    {
        const Polynomial f(std::vector<std::uint32_t>(10, 1));
        const Polynomial g{0, 1, 1};
        assert(fps_compose(f, g, n) == Naive(f, g, n));
    }
    for (std::size_t n : {255, 256, 257, 258, 270})
    {
        for (std::size_t m : {3, 4, 8, 10, 11, 12})
        {
            const Polynomial f(std::vector<std::uint32_t>(m, kMod - 1));
            Polynomial g(std::vector<std::uint32_t>(n, kMod - 3));
            g.set(0, 0);
            assert(fps_compose(f, g, n) == Naive(f, g, n));
            g.set(1, 0);
            g.set(2, 0);
            assert(fps_compose(f, g, n) == Naive(f, g, n));
        }
    }

    CheckProjection({3, 4, 2}, {}, 5, 9);
    CheckProjection({3, 4, 2}, {0, 0, 0, 8}, 2, 11);
    CheckProjection({3, 4, 2}, {1, 2}, 3, 2);
    CheckProjection({3, 4, 2}, {1}, 12, 2);
    CheckProjection({3, 4, 2}, {1, 7, 19}, 6, 6);
    // 非零の定数項、短い重みと長い重み、Y の列を途中で切る場合。
    for (std::size_t count : {6, 8, 9, 16, 17, 32, 33, 64})
    {
        CheckProjection({2, 1, 3, 4}, {1, 0, 1}, 255, count);
        CheckProjection({0, 1, 0, 1}, Polynomial(std::vector<std::uint32_t>(263, 2)), 256, count);
    }
    CheckProjection({2, 0, 0, 1, 2}, {1, 3}, 5, 2);
    CheckInverse({0, 4, 0, 0, 5, 0, 0}, 42);
    CheckInverse({0, 4, 0, 0, 0}, 29);
    CheckInverse({0, 4, 0, 0, 1, 0, 1}, 64);
    // 外側は定数と一つの高次項だけ。残りの長さが 1 や 2 の冪をまたぐ場合。
    for (std::size_t precision : {10, 11, 17, 21, 26, 27, 64, 65, 93})
    {
        Polynomial outer(precision);
        outer.set(0, 2);
        outer.set(9, kMod - 1);
        const Polynomial inner{0, 3, kMod - 2, 0, 5};
        assert(fps_compose(outer, inner, precision) == Naive(outer, inner, precision));
    }
    // 最初の非零次数と Y の列数を変え、列を打ち切る境界の両側を通す。
    // G=X^r-X^s, s=N-r(k-1) なら G^k=X^(rk) mod X^N。
    // F=1+Y+...+Y^(k-1) に対し (1-G)F(G)=1-X^(rk) を調べる。
    for (const std::size_t r : {1, 2, 3, 5})
    {
        constexpr std::size_t n = 2048;
        const auto threshold = n / std::bit_floor(r) / 8;
        for (const auto k : {threshold - 1, threshold, threshold + 1})
        {
            const auto s = n - r * (k - 1);
            Polynomial g(s + 1);
            g.set(r, 1);
            g.set(s, kMod - 1);
            const Polynomial f(std::vector<std::uint32_t>(k, 1));
            const auto h = fps_compose(f, g, n);
            for (std::size_t i = 0; i < n; ++i)
            {
                std::uint64_t v = h[i];
                if (i >= r)
                {
                    v += kMod - h[i - r];
                }
                if (i >= s)
                {
                    v += h[i - s];
                }
                assert(v % kMod == (i == 0 ? 1u : i == r * k ? kMod - 1 : 0u));
            }
        }
    }

    assert(fps_compose({1, 2, 3}, {0, 0, 5}, 1) == Polynomial{1});
    assert((fps_compose({1, 2, 3}, {0, 4, 5}, 4) == Polynomial{1, 8, 58, 120}));
    assert((fps_compose({}, {0, 3}, 4) == Polynomial{0, 0, 0, 0}));
    assert((fps_compositional_inverse({0, 4}, 1) == Polynomial{0}));
    for (const auto &invalid : {Polynomial{1, 1}, Polynomial{0, 0, 1}})
    {
        try
        {
            static_cast<void>(fps_compositional_inverse(invalid, 4));
            assert(false);
        }
        catch (const std::invalid_argument &)
        {
        }
    }
    try
    {
        static_cast<void>(fps_compose({1}, {1}, 4));
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
    try
    {
        static_cast<void>(fps_compose({1}, {0, 1}, (std::size_t{1} << 18) + 1));
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
    for (const std::size_t oversized : {std::size_t{1} << 18, (std::size_t{1} << 18) + 1})
    {
        try
        {
            static_cast<void>(fps_power_projection({0, 1}, {1}, oversized, 1));
            assert(false);
        }
        catch (const std::length_error &)
        {
        }
    }
    try
    {
        static_cast<void>(fps_power_projection({0, 1}, {1}, 2, (std::size_t{1} << 18) + 1));
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
    try
    {
        static_cast<void>(fps_compositional_inverse({0, 1}, (std::size_t{1} << 18) + 1));
        assert(false);
    }
    catch (const std::length_error &)
    {
    }

    std::mt19937 random(59437);
    for (const std::size_t precision : {2, 3, 4, 5, 7, 15, 16, 31, 47, 64, 65, 89})
    {
        for (std::size_t trial = 0; trial < 4; ++trial)
        {
            Polynomial outer(precision + trial);
            Polynomial inner(precision > trial ? precision - trial : 0);
            for (std::size_t i = 0; i < outer.size(); ++i)
            {
                outer.set(i, random());
            }
            for (std::size_t i = 1 + trial; i < inner.size(); ++i)
            {
                inner.set(i, random());
            }
            assert(fps_compose(outer, inner, precision) == Naive(outer, inner, precision));
            CheckProjection(inner, outer, precision - 1, precision + 3);
            inner.resize(std::max(inner.size(), std::size_t{1}));
            inner.set(0, random());
            CheckProjection(inner, outer, precision - 1, precision + 1);
        }
        Polynomial value(precision);
        value.set(1, 1 + random() % (kMod - 1));
        for (std::size_t i = 2; i < precision; ++i)
        {
            value.set(i, random());
        }
        CheckInverse(value, precision);
    }

    // 内側の先頭次数を保ったまま、外側の項数で Y の幅を打ち切る。
    for (const std::size_t m : {11, 23, 32, 33})
    {
        constexpr std::size_t n = 65536;
        const Polynomial f(std::vector<std::uint32_t>(m, kMod - 2));
        const Polynomial g{0, 1, 3};
        assert(fps_compose(f, g, n) == Naive(f, g, n));
    }
    constexpr std::size_t kLarge = 131071;
    const Polynomial geometric(std::vector<std::uint32_t>(kLarge, 1));
    const auto fibonacci = fps_compose(geometric, {0, 1, 1}, kLarge);
    assert(fibonacci[0] == 1 && fibonacci[1] == 1);
    for (std::size_t i = 2; i < kLarge; ++i)
    {
        assert(fibonacci[i] == (fibonacci[i - 1] + fibonacci[i - 2]) % kMod);
    }
    auto geometric_times_x = geometric;
    geometric_times_x.set(0, 0);
    const auto inverse = fps_compositional_inverse(geometric_times_x, kLarge);
    assert(inverse[0] == 0);
    for (std::size_t i = 1; i < kLarge; ++i)
    {
        assert(inverse[i] == (i % 2 == 1 ? 1 : kMod - 1));
    }
}
