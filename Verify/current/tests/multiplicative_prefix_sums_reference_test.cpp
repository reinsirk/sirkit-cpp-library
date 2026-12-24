// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Multiplicative_Prefix_Sums.cpp"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
std::uint64_t Direct(unsigned n, unsigned a, unsigned b)
{
    std::uint64_t value = 1;
    for (unsigned p = 2; p <= n / p; ++p)
    {
        unsigned exponent = 0;
        while (n % p == 0)
        {
            ++exponent;
            n /= p;
        }
        if (exponent != 0)
        {
            value *= std::uint64_t{a} * exponent + std::uint64_t{b} * p;
        }
    }
    if (n > 1)
    {
        value *= a + std::uint64_t{b} * n;
    }
    return value;
}

void Check(unsigned n, unsigned a, unsigned b)
{
    using u64 = std::uint64_t;
    const auto is_prime = [](unsigned value)
    {
        if (value < 2)
        {
            return false;
        }
        for (unsigned p = 2; p <= value / p; ++p)
        {
            if (value % p == 0)
            {
                return false;
            }
        }
        return true;
    };
    std::vector<u64> count(n + 1), prime_weight(n + 1), expected(n + 1);
    for (unsigned i = 1; i <= n; ++i)
    {
        count[i] = count[i - 1];
        prime_weight[i] = prime_weight[i - 1];
        if (is_prime(i))
        {
            ++count[i];
            prime_weight[i] += i;
        }
        expected[i] = expected[i - 1] + Direct(i, a, b);
    }
    const sirkit::MultiplicativePrefixSums sieve(n);
    auto counts = sieve.prime_counts();
    assert(sieve.n() == n);
    assert(!sieve.index_of(0));
    assert(!sieve.index_of(static_cast<u64>(n) + 1));
    assert(!sieve.index_of(std::numeric_limits<u64>::max()));
    const auto primes = sieve.prime_prefix_sums([](u64 p)
                                                {
                                                    return p;
                                                },
                                                [](u64 x)
                                                {
                                                    return x * (x + 1) / 2;
                                                });
    std::vector<unsigned> coordinates;
    for (unsigned divisor = n; divisor >= 1; --divisor)
    {
        const auto value = n / divisor;
        if (coordinates.empty() || coordinates.back() != value)
        {
            coordinates.push_back(value);
        }
    }
    assert(sieve.size() == coordinates.size());
    for (unsigned x = 1; x <= n; ++x)
    {
        assert(sieve.index_of(x).has_value() == std::binary_search(coordinates.begin(), coordinates.end(), x));
    }
    for (std::size_t i = 0; i < coordinates.size(); ++i)
    {
        const auto coordinate = sieve.quotient(i);
        assert(coordinate == coordinates[i]);
        assert(sieve.index_of(coordinate) == i);
        assert(counts[i] == count[coordinate]);
        assert(primes[i] == prime_weight[coordinate]);
        counts[i] = counts[i] * a + primes[i] * b;
    }
    const auto at_power = [&](u64 p, unsigned exponent)
    {
        return std::uint64_t{a} * exponent + p * b;
    };
    const auto copy = counts;
    assert(sieve.prefix_sum(counts, at_power) == expected.back());
    assert(counts == copy);
    const auto answer = sieve.prefix_sums(std::move(counts), at_power);
    for (std::size_t i = 0; i < coordinates.size(); ++i)
    {
        assert(answer[i] == expected[coordinates[i]]);
    }
}

std::uint64_t Triangular(std::uint64_t value)
{
    return (value & 1) != 0 ? value * (value / 2 + 1) : (value / 2) * (value + 1);
}

void CheckDividendWidth()
{
    using u64 = std::uint64_t;
    constexpr u64 kN = static_cast<u64>(std::numeric_limits<std::uint32_t>::max()) + 20;
    const sirkit::MultiplicativePrefixSums sieve(kN);
    const auto at_power = [](u64 prime, unsigned exponent)
    {
        u64 result = 1;
        for (unsigned i = 0; i < exponent; ++i)
        {
            result *= prime;
        }
        return result;
    };
    auto prime_sums = sieve.prime_prefix_sums([](u64 prime)
                                              {
                                                  return prime;
                                              },
                                              Triangular);
    const auto copy = prime_sums;
    assert(sieve.prefix_sum(prime_sums, at_power) == Triangular(kN));
    assert(prime_sums == copy);
    const auto all = sieve.prefix_sums(std::move(prime_sums), at_power);
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        assert(all[i] == Triangular(sieve.quotient(i)));
    }
}

void CheckDivisorCounts()
{
    using u64 = std::uint64_t;
    constexpr u64 n = 16777259;
    const sirkit::MultiplicativePrefixSums sieve(n);
    auto prime_sums = sieve.prime_counts();
    for (auto &value : prime_sums)
    {
        value *= 2;
    }
    // Each divisor d is counted for all floor(n/d) multiples of d.
    u64 expected = 0;
    for (u64 first = 1; first <= n;)
    {
        const auto quotient = n / first;
        const auto last = n / quotient;
        expected += quotient * (last - first + 1);
        first = last + 1;
    }
    assert(sieve.prefix_sum(prime_sums, [](u64, unsigned exponent) { return u64{exponent} + 1; }) == expected);
}

void CheckPowers(std::uint64_t n)
{
    using u64 = std::uint64_t;
    const sirkit::MultiplicativePrefixSums sieve(n);
    const auto at_power = [](u64, unsigned e)
    {
        return static_cast<u64>(e % 2 == 0);
    };
    std::vector<u64> zeros(sieve.size());
    const auto one = sieve.prefix_sum(zeros, at_power);
    const auto all = sieve.prefix_sums(zeros, at_power);
    assert(all.back() == one);
    u64 root = 0;
    for (u64 i = 0; i < sieve.size(); ++i)
    {
        const auto x = sieve.quotient(i);
        while ((root + 1) * (root + 1) <= x)
        {
            ++root;
        }
        assert(all[i] == root);
        assert(sieve.index_of(x) == i);
    }
}

void CheckNarrowUnsigned()
{
    using u64 = std::uint64_t;
    using Value = std::uint16_t;
    constexpr u64 n = 123456789;
    const sirkit::MultiplicativePrefixSums sieve(n);
    auto primes = sieve.prime_prefix_sums([](u64 p)
                                          {
                                              return static_cast<Value>(p);
                                          },
                                          [](u64 x)
                                          {
                                              return static_cast<Value>(Triangular(x));
                                          });
    const auto at_power = [](u64 p, unsigned e)
    {
        u64 value = 1;
        for (unsigned i = 0; i < e; ++i)
        {
            value *= p;
        }
        return static_cast<Value>(value);
    };
    assert(sieve.prefix_sum(primes, at_power) == static_cast<Value>(Triangular(n)));
    const auto all = sieve.prefix_sums(std::move(primes), at_power);
    for (u64 i = 0; i < sieve.size(); ++i)
    {
        assert(all[i] == static_cast<Value>(Triangular(sieve.quotient(i))));
    }
}

struct SubtractableWeight
{
    std::uint64_t value;

    SubtractableWeight &operator-=(SubtractableWeight other)
    {
        value -= other.value;
        return *this;
    }

    friend SubtractableWeight operator-(SubtractableWeight left, SubtractableWeight right)
    {
        return left -= right;
    }

    friend SubtractableWeight operator*(SubtractableWeight left, SubtractableWeight right)
    {
        return {left.value * right.value};
    }
};

void CheckSubtractionOnlyWeight()
{
    const sirkit::MultiplicativePrefixSums sieve(std::uint64_t{1} << 24);
    const auto counts = sieve.prime_counts();
    const auto wrapped = sieve.prime_prefix_sums(
        [](std::uint64_t) { return SubtractableWeight{1}; },
        [](std::uint64_t value) { return SubtractableWeight{value}; });
    const auto one = [](std::uint64_t, unsigned)
    {
        return SubtractableWeight{1};
    };
    assert(counts.size() == wrapped.size());
    assert(sieve.prefix_sum(wrapped, one).value == sieve.n());
    const auto all = sieve.prefix_sums(wrapped, one);
    for (std::size_t i = 0; i < counts.size(); ++i)
    {
        assert(counts[i] == wrapped[i].value);
        assert(all[i].value == sieve.quotient(i));
    }
}
}

int main()
{
    // Include both sides of the direct table boundary at 32^2.
    for (unsigned n : {1u, 2u, 3u, 4u, 7u, 8u, 9u, 15u, 16u, 17u, 18u, 19u, 29u, 64u, 100u, 255u, 256u, 257u,
                       624u, 625u, 626u, 1023u, 1024u, 1025u, 2401u, 4095u, 4096u, 15551u})
    {
        Check(n, n % 5, n % 7);
    }
    Check(4097, std::numeric_limits<unsigned>::max() - 2, std::numeric_limits<unsigned>::max() - 3);
    CheckDividendWidth();
    CheckDivisorCounts();
    CheckSubtractionOnlyWeight();
    CheckNarrowUnsigned();
    // For m = 17^2 the first lookahead reaches q = 17*m.
    // D changes from 17*m - 1 to 17*m at this boundary.
    constexpr std::uint64_t divisor = 17u * 17u * 17u;
    CheckPowers(divisor * (divisor + 1) - 1);
    CheckPowers(divisor * (divisor + 1));
    CheckPowers(divisor * (divisor + 1) + 1);
    for (const std::uint64_t root : {1025u, 4097u})
    {
        CheckPowers(root * root - 1);
        CheckPowers(root * root);
        CheckPowers(root * root + 1);
    }
#ifndef SKIP_RUNTIME_CHECKS
    using Sieve = sirkit::MultiplicativePrefixSums;
    try
    {
        static_cast<void>(Sieve(0));
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
    const Sieve sieve(7);
    try
    {
        const std::vector<std::uint64_t> excess(sieve.size() + 1);
        static_cast<void>(sieve.prefix_sum(excess, [](std::uint64_t, unsigned)
                                          {
                                              return std::uint64_t{1};
                                          }));
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
    try
    {
        static_cast<void>(sieve.quotient(sieve.size()));
        assert(false);
    }
    catch (const std::out_of_range &)
    {
    }
    try
    {
        static_cast<void>(sieve.prefix_sums<std::uint64_t>({}, [](std::uint64_t, unsigned)
                                                           {
                                                               return std::uint64_t{1};
                                                           }));
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
#endif
}
