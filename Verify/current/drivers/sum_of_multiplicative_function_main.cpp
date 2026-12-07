// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
class Residue
{
    static constexpr std::uint32_t kModulus = 469762049;
    static constexpr std::uint32_t kNegativeInverse = []
    {
        auto inverse = kModulus;
        for (int i = 0; i < 5; ++i)
        {
            inverse *= 2 - kModulus * inverse;
        }
        return 0u - inverse;
    }();
    static constexpr auto kRadix = (std::uint64_t{1} << 32) % kModulus;
    static constexpr auto kRadixSquared = kRadix * kRadix % kModulus;
    std::uint32_t value_;

    static std::uint32_t reduce(std::uint64_t product) noexcept
    {
        const auto correction = static_cast<std::uint32_t>(product) * kNegativeInverse;
        return static_cast<std::uint32_t>((product + std::uint64_t{correction} * kModulus) >> 32);
    }

public:
    // Store Montgomery residues below 2P, and normalize only at output.
    Residue(std::uint64_t value = 0) : value_(reduce(value % kModulus * kRadixSquared))
    {
    }

    Residue &operator+=(Residue other)
    {
        const auto sum = value_ + other.value_;
        value_ = std::min(sum, sum - 2 * kModulus);
        return *this;
    }

    Residue &operator-=(Residue other)
    {
        const auto difference = value_ - other.value_;
        value_ = std::min(difference, difference + 2 * kModulus);
        return *this;
    }

    friend Residue operator+(Residue left, Residue right)
    {
        return left += right;
    }

    friend Residue operator-(Residue left, Residue right)
    {
        return left -= right;
    }

    friend Residue operator*(Residue left, Residue right)
    {
        left.value_ = reduce(std::uint64_t{left.value_} * right.value_);
        return left;
    }

    [[nodiscard]] std::uint32_t value() const
    {
        const auto canonical = reduce(value_);
        return std::min(canonical, canonical - kModulus);
    }
};

struct PrimeSums
{
    Residue count;
    Residue sum;

    explicit PrimeSums(std::uint64_t value = 0) : count(value), sum(value)
    {
    }

    PrimeSums(Residue count_value, Residue sum_value) : count(count_value), sum(sum_value)
    {
    }

    PrimeSums &operator-=(PrimeSums other)
    {
        count -= other.count;
        sum -= other.sum;
        return *this;
    }

    friend PrimeSums operator-(PrimeSums left, PrimeSums right)
    {
        return left -= right;
    }

    friend PrimeSums operator*(PrimeSums left, PrimeSums right)
    {
        return {left.count * right.count, left.sum * right.sum};
    }
};
}

int main()
{
    int count{};
    verify_in >> count;
    while (count-- > 0)
    {
        std::uint64_t n{};
        std::uint32_t a_raw{}, b_raw{};
        verify_in >> n >> a_raw >> b_raw;
        const Residue a = a_raw, b = b_raw;
        const sirkit::MultiplicativePrefixSums sieve(n);
        std::vector<Residue> values;
        {
            const auto prime_sums = sieve.prime_prefix_sums([](std::uint64_t p)
                                                            {
                                                                return PrimeSums{Residue{1}, Residue{p}};
                                                            },
                                                            [](std::uint64_t x)
                                                            {
                                                                const auto sum = x % 2 != 0 ? Residue{x} * Residue{x / 2 + 1} : Residue{x / 2} * Residue{x + 1};
                                                                return PrimeSums{Residue{x}, sum};
                                                            });
            values.reserve(prime_sums.size());
            for (const auto &entry : prime_sums)
            {
                values.emplace_back(a * entry.count + b * entry.sum);
            }
        }
        const auto answer = sieve.prefix_sum(values, [&](std::uint64_t prime, unsigned exponent)
                                             {
                                                 return a * Residue{exponent} + b * Residue{prime};
                                             });
        verify_out << answer.value() << '\n';
    }
}
