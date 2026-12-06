// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Prime_Discrete_Logarithm.cpp"
#include <array>
#include <cassert>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace
{
std::vector<std::uint32_t> Powers(std::uint32_t prime, std::uint32_t base)
{
    std::vector<std::uint32_t> values;
    std::uint32_t value = 1;
    do
    {
        values.push_back(value);
        value = static_cast<std::uint32_t>(static_cast<std::uint64_t>(value) * base % prime);
    } while (value != 1);
    return values;
}

void CheckSmall(std::uint32_t prime)
{
    for (std::uint32_t base = 1; base < prime; ++base)
    {
        const auto expected = Powers(prime, base);
        if (expected.size() != prime - 1)
        {
#ifndef SKIP_RUNTIME_CHECKS
            try
            {
                const sirkit::PrimeDiscreteLogarithm invalid(prime, base);
                assert(false);
            }
            catch (const std::invalid_argument &)
            {
            }
#endif
            continue;
        }
        for (const auto count : {0u, 1u, 10u, 200u})
        {
            const sirkit::PrimeDiscreteLogarithm calculator(prime, base, count);
            for (std::uint32_t exponent = 0; exponent < prime - 1; ++exponent)
            {
                assert(calculator.log(expected[exponent]) == exponent);
            }
        }
    }
}

std::uint32_t ReferencePower(std::uint64_t base, std::uint32_t exponent, std::uint32_t prime)
{
    std::uint64_t value = 1;
    while (exponent != 0)
    {
        if ((exponent & 1u) != 0)
        {
            value = value * base % prime;
        }
        base = base * base % prime;
        exponent >>= 1;
    }
    return static_cast<std::uint32_t>(value);
}
}

int main()
{
    for (const auto prime : {2u, 3u, 5u, 7u, 11u, 13u, 17u, 19u, 29u, 41u, 59u, 61u, 101u})
    {
        CheckSmall(prime);
    }
    constexpr auto kPrime = 65537u;
    constexpr auto kRoot = 3u;
    const auto expected = Powers(kPrime, kRoot);
    assert(expected.size() == kPrime - 1);
    const sirkit::PrimeDiscreteLogarithm sparse(kPrime, kRoot, 1);
    const sirkit::PrimeDiscreteLogarithm dense(kPrime, kRoot, 4096);
    std::mt19937 random(214);
    for (int i = 0; i < 1024; ++i)
    {
        const auto exponent = random() % expected.size();
        assert(sparse.log(expected[exponent]) == exponent);
        assert(dense.log(expected[exponent]) == exponent);
    }
    assert(sparse.log(1) == 0);
    assert(sparse.log(expected.back()) == expected.size() - 1);
    assert(dense.log(expected.back()) == expected.size() - 1);
    constexpr std::uint32_t kLargePrime = 4294967291u;
    const sirkit::PrimeDiscreteLogarithm large(kLargePrime, 2);
    for (const auto exponent : {0u, 1u, 61729u, 65536u, 1234567890u, kLargePrime - 2})
    {
        assert(large.log(ReferencePower(2, exponent, kLargePrime)) == exponent);
    }
    // 999999677 では法の位数と試行の歩幅が41を共有し、関係式だけでは2の対数を一意に定められない。
    for (const auto &[prime, root] : {std::array{4200013u, 2u}, std::array{998244353u, 3u},
                                     std::array{999606779u, 994675387u}, std::array{999999677u, 2u},
                                     std::array{kLargePrime, 2u}})
    {
        const sirkit::PrimeDiscreteLogarithm reduced(prime, root, 256);
        for (const auto exponent : {0u, 1u, (prime - 1) / 2, prime - 2})
        {
            assert(reduced.log(ReferencePower(root, exponent, prime)) == exponent);
        }
        for (int i = 0; i < 1024; ++i)
        {
            const auto exponent = static_cast<std::uint32_t>(random() % (prime - 1));
            assert(reduced.log(ReferencePower(root, exponent, prime)) == exponent);
        }
    }
    // 同じ法でも原始根を変えると、前計算で得られる関係式と消去の順序が変わる。
    for (const auto prime : {998244353u, 1000000007u})
    {
        const auto root = prime == 998244353u ? 3u : 5u;
        const auto inverse_root = ReferencePower(root, prime - 2, prime);
        const sirkit::PrimeDiscreteLogarithm reduced(prime, inverse_root, 256);
        for (const auto exponent : {0u, 1u, 2u, (prime - 1) / 2, prime / 3, prime - 2})
        {
            assert(reduced.log(ReferencePower(inverse_root, exponent, prime)) == exponent);
        }
        for (const auto value : {2u, 3u, 31u, 73u, 77u, 127u, 4093u})
        {
            const auto exponent = reduced.log(value);
            assert(exponent < prime - 1 && ReferencePower(inverse_root, exponent, prime) == value);
        }
    }
    {
        const sirkit::PrimeDiscreteLogarithm table(7, 3);
        std::array values{1u, 2u, 3u, 4u, 5u, 6u};
        table.log_batch(values);
        assert((values == std::array{0u, 2u, 1u, 4u, 5u, 3u}));
    }
    for (const auto &[prime, root] : {std::array{998244353u, 3u}, std::array{999606779u, 994675387u},
                                     std::array{kLargePrime, 2u}})
    {
        const sirkit::PrimeDiscreteLogarithm table(prime, root, 200000);
        constexpr std::uint64_t buckets = 1u << 18;
        std::vector<std::uint32_t> values{1, 2, prime / 2, prime / 2 + 1, prime - 2, prime - 1, 256};
        // 分数を選び直す境界の両側と、その符号を反転した値を照合する。
        for (std::uint64_t i = 1; i < buckets / 2; i += 2039)
        {
            const auto left = static_cast<std::uint32_t>((2 * i + 1) * prime / (2 * buckets));
            values.push_back(left);
            values.push_back(left + 1);
            values.push_back(prime - left);
            values.push_back(prime - left - 1);
        }
        const auto original = values;
        table.log_batch(values);
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            assert(values[i] < prime - 1);
            assert(ReferencePower(root, values[i], prime) == original[i]);
            assert(table.log(original[i]) == values[i]);
        }
#ifndef SKIP_RUNTIME_CHECKS
        for (const auto invalid_value : {0u, prime})
        {
            std::array invalid{2u, invalid_value};
            try
            {
                table.log_batch(invalid);
                assert(false);
            }
            catch (const std::out_of_range &)
            {
                assert((invalid == std::array{2u, invalid_value}));
            }
        }
#endif
    }
#ifndef SKIP_RUNTIME_CHECKS
    assert(!sirkit::detail::is_prime_u32(1));
    for (const auto &pair : {std::array{7u, 0u}, std::array{7u, 7u}, std::array{1u, 1u}, std::array{4u, 1u},
                             std::array{9u, 1u}, std::array{25u, 1u}, std::array{49u, 1u}, std::array{121u, 1u},
                             std::array{169u, 1u}})
    {
        try
        {
            const sirkit::PrimeDiscreteLogarithm invalid(pair[0], pair[1]);
            assert(false);
        }
        catch (const std::invalid_argument &)
        {
        }
    }
    for (const auto value : {0u, kPrime})
    {
        try
        {
            static_cast<void>(sparse.log(value));
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
    for (const auto prime : {167772161u, 469762049u, 754974721u, 998244353u, 1000000007u,
                             1000000009u, 1004535809u, 1224736769u, 2013265921u})
    {
        try
        {
            const sirkit::PrimeDiscreteLogarithm invalid(prime, 1);
            assert(false);
        }
        catch (const std::invalid_argument &error)
        {
            assert(error.what() == std::string_view("PrimeDiscreteLogarithm: primitive root required"));
        }
    }
#endif
}
