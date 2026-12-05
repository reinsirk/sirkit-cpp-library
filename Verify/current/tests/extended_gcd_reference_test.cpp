// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Extended_Gcd.cpp"

#include <array>
#include <bit>
#include <boost/multiprecision/cpp_int.hpp>
#include <cassert>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>

namespace
{
using I = std::int64_t;
using U = std::uint64_t;
using boost::multiprecision::cpp_int;

void check(I a, I b)
{
    const auto [gcd, x, y] = sirkit::extended_gcd(a, b);
    const cpp_int abs_a = boost::multiprecision::abs(cpp_int{a});
    const cpp_int abs_b = boost::multiprecision::abs(cpp_int{b});
    assert(gcd == std::gcd(abs_a.convert_to<U>(), abs_b.convert_to<U>()));
    assert(cpp_int{a} * x + cpp_int{b} * y == gcd);
}
}

int main()
{
    constexpr auto regular = sirkit::extended_gcd(30, -18);
    static_assert(regular.gcd == 6 && 30 * regular.x - 18 * regular.y == 6);
    constexpr auto zero = sirkit::extended_gcd(0, 0);
    static_assert(zero.gcd == 0 && zero.x == 0 && zero.y == 0);
    check(0, 0);
    constexpr I kMin = std::numeric_limits<I>::min();
    constexpr I kMax = std::numeric_limits<I>::max();
    const std::array<I, 10> edges{kMin, kMin + 1, kMin + 2, -2, -1, 0, 1, 2, kMax - 1, kMax};
    for (const auto a : edges)
    {
        for (const auto b : edges)
        {
            check(a, b);
        }
    }
    for (I a = -45; a <= 45; ++a)
    {
        for (I b = -45; b <= 45; ++b)
        {
            check(a, b);
        }
    }
    check(7'540'113'804'746'346'429, 4'660'046'610'375'530'309);
    std::mt19937_64 rng(961237);
    for (int trial = 0; trial < 10'000; ++trial)
    {
        const auto a = std::bit_cast<I>(static_cast<U>(rng()));
        const auto b = std::bit_cast<I>(static_cast<U>(rng()));
        check(a, b);
    }
}
