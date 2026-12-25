// SPDX-License-Identifier: CC0-1.0
#include "../Math/Multiplicative_Prefix_Sums.cpp"
#include <cstdint>
#include <iostream>

int main()
{
    const sirkit::MultiplicativePrefixSums sieve(10);
    auto primes = sieve.prime_counts();
    const auto index = sieve.index_of(sieve.n() / 2);
    if (index)
    {
        std::cout << sieve.quotient(*index) << ' ' << primes[*index] << '\n'; // 5 3
    }
    for (auto &count : primes)
    {
        count *= 2;
    }
    const auto sum = sieve.prefix_sum(primes, [](std::uint64_t, unsigned exponent)
                                      {
                                          return static_cast<std::uint64_t>(exponent + 1);
                                      });
    std::cout << sum << '\n'; // 27
}
