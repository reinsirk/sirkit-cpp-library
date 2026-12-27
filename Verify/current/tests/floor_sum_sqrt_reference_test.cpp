// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Floor_Sum_Sqrt.cpp"
#include "../../../Math/Floor_Sum_Sqrt.cpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <random>
#include <source_location>
#include <stdexcept>
#include <utility>
#include <boost/multiprecision/cpp_int.hpp>

namespace
{
using Big = boost::multiprecision::uint256_t;
using sirkit::sum_floor_sqrt;
using sirkit::sum_floor_sqrt_mod;
constexpr auto kMax = std::numeric_limits<std::uint32_t>::max();
constexpr auto kMaxSum = std::numeric_limits<std::uint64_t>::max();

static_assert(sum_floor_sqrt(0, 2) == 0);
static_assert(sum_floor_sqrt(3, 2) == 7);
static_assert(sum_floor_sqrt(4, 9) == 30);
static_assert(sum_floor_sqrt_mod(1'000'000'000, 1'000'000'000, 998244353) == 471707364);

void require(bool ok, std::source_location where = std::source_location::current())
{
    if (!ok)
    {
        std::fprintf(stderr, "floor_sum_sqrt check failed at line %u\n", static_cast<unsigned>(where.line()));
        std::abort();
    }
}

template <class Exception, class Operation>
void rejects(Operation operation)
{
    try
    {
        operation();
    }
    catch (const Exception &)
    {
        return;
    }
    require(false);
}

// √a を下から分母 2^96 の有理数で近似し、通常の有理係数の floor sum で照合する。
// i√a が整数でなければ直下の整数との差は 1/(2i√a) より大きい。
// i√a < 2^48 かつ近似誤差は 2^-64 未満なので、切り捨てた値は変わらない。
Big reference(std::uint32_t count, std::uint32_t a)
{
    Big n = Big(count) + 1, denominator = Big(1) << 96;
    Big slope = sqrt(Big(a) << 192), offset = 0, result = 0;
    while (n != 0)
    {
        result += (slope / denominator) * n * (n - 1) / 2 + (offset / denominator) * n;
        slope %= denominator;
        offset %= denominator;
        const Big height = slope * n + offset;
        n = height / denominator;
        offset = height % denominator;
        std::swap(slope, denominator);
    }
    return result;
}

void check(std::uint32_t n, std::uint32_t a, std::uint32_t mod)
{
    const auto expected = reference(n, a);
    require(sum_floor_sqrt_mod(n, a, mod) == expected % mod);
    if (expected <= kMaxSum)
    {
        require(sum_floor_sqrt(n, a) == expected);
    }
    else
    {
        rejects<std::overflow_error>([&] { (void)sum_floor_sqrt(n, a); });
    }
}

void small_inputs()
{
    for (std::uint32_t a = 0; a <= 256; ++a)
    {
        std::uint64_t sum = 0, term = 0;
        for (std::uint32_t n = 0; n <= 100; ++n)
        {
            while ((term + 1) * (term + 1) <= n * n * a)
            {
                ++term;
            }
            sum += term;
            require(sum_floor_sqrt(n, a) == sum);
            require(sum_floor_sqrt_mod(n, a, 6) == sum % 6);
        }
        require(reference(100, a) == sum);
    }
}

void boundaries()
{
    // 2^32 √(2^32-1) は整数のすぐ下で、binary64の近似値をそのまま切り捨てると1大きい。
    require(sirkit::detail::FloorSumSqrtScaled(kMax) == 281'474'976'677'887);
    for (auto n : {0U, 1U, 2U, 3U, 65'535U, 1'000'000'000U, kMax - 1, kMax})
    {
        for (auto a : {0U, 1U, 2U, 3U, 4U, 5U, 65535U * 65535 - 1, 65535U * 65535, 65535U * 65535 + 1, kMax})
        {
            check(n, a, kMax);
        }
    }
    // √2 の連分数の近似分数。n√2 が整数のすぐ上とすぐ下になる場合を調べる。
    std::uint64_t previous = 0, current = 1;
    while (current < kMax)
    {
        const auto n = static_cast<std::uint32_t>(current);
        check(n - 1, 2, 1);
        check(n, 2, 998244353);
        check(n + 1, 2, 1U << 31);
        const auto next = 2 * current + previous;
        previous = current;
        current = next;
    }
    // 和が64ビットに収まる最大の n とその直後。
    for (auto a : {5U, 9U, 10U, 999'950'883U, 999'950'884U, kMax})
    {
        std::uint32_t lo = 0, hi = kMax;
        while (hi - lo > 1)
        {
            const auto mid = lo + (hi - lo) / 2;
            (reference(mid, a) <= kMaxSum ? lo : hi) = mid;
        }
        check(lo, a, 1'000'000'007);
        check(hi, a, 1'000'000'007);
    }
    rejects<std::invalid_argument>([] { (void)sum_floor_sqrt_mod(0, 0, 0); });
    rejects<std::invalid_argument>([] { (void)sum_floor_sqrt_mod(kMax, kMax, 0); });
}
}

int main()
{
    small_inputs();
    boundaries();
    std::mt19937 rng(488);
    for (int i = 0; i < 1000; ++i)
    {
        const auto n = static_cast<std::uint32_t>(rng());
        const auto a = static_cast<std::uint32_t>(rng());
        const auto modulus = static_cast<std::uint32_t>(rng() % kMax + 1);
        check(n, a, modulus);
        check(n >> 8, a, modulus);
    }
}
