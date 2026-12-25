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
    friend struct PrimeSums;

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

    [[nodiscard]] bool is_one() const noexcept
    {
        return value_ == kRadix || value_ == kRadix + kModulus;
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

    [[nodiscard]] static Residue triangular(Residue x)
    {
        return x * (x + Residue{1}) * Residue{(kModulus + 1) / 2};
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

    PrimeSums() = default;

    explicit PrimeSums(std::uint64_t value) : count(value), sum(value)
    {
    }

    PrimeSums(Residue count_value, Residue sum_value) : count(count_value), sum(sum_value)
    {
    }

#if !defined(SIRKIT_DISABLE_SIMD) && defined(__SSE2__) && (defined(__GNUC__) || defined(__clang__))
    // Keep the two Montgomery residues independent even when a lane
    // underflows. Unsigned minimum corrects both at once.
    using Lanes = std::uint32_t __attribute__((vector_size(8)));

    [[nodiscard]] Lanes lanes() const
    {
        return Lanes{count.value_, sum.value_};
    }

    void assign(Lanes values)
    {
        count.value_ = values[0];
        sum.value_ = values[1];
    }

    PrimeSums &operator+=(PrimeSums other)
    {
        const auto x = lanes() + other.lanes();
        const auto y = x - 2 * Residue::kModulus;
        assign(x < y ? x : y);
        return *this;
    }

    PrimeSums &operator-=(PrimeSums other)
    {
        const auto x = lanes() - other.lanes();
        const auto y = x + 2 * Residue::kModulus;
        assign(x < y ? x : y);
        return *this;
    }
#else
    PrimeSums &operator+=(PrimeSums other)
    {
        count += other.count;
        sum += other.sum;
        return *this;
    }

    PrimeSums &operator-=(PrimeSums other)
    {
        count -= other.count;
        sum -= other.sum;
        return *this;
    }
#endif

    friend PrimeSums operator-(PrimeSums left, PrimeSums right)
    {
        return left -= right;
    }

    friend PrimeSums operator*(const PrimeSums &left, const PrimeSums &right)
    {
        // The factor on the left usually represents one integer.
        if (left.count.is_one()) [[likely]]
        {
            return {right.count, left.sum * right.sum};
        }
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
        if (a_raw == 0 && b_raw == 0)
        {
            verify_out << 1 << '\n';
            continue;
        }
        const Residue a = a_raw, b = b_raw;
        const sirkit::MultiplicativePrefixSums sieve(n);
        std::vector<Residue> values;
        if (b_raw == 0)
        {
            const auto counts = sieve.prime_counts();
            values.reserve(counts.size());
            for (const auto x : counts)
            {
                values.emplace_back(a * Residue{x});
            }
        }
        else if (a_raw == 0)
        {
            values = sieve.prime_prefix_sums([](std::uint64_t p)
                                             {
                                                 return Residue{p};
                                             },
                                             [](std::uint64_t x)
                                             {
                                                 return Residue::triangular(Residue{x});
                                             });
            for (auto &x : values)
            {
                x = b * x;
            }
        }
        else
        {
            const auto prime_sums = sieve.prime_prefix_sums([](std::uint64_t p)
                                                            {
                                                                return PrimeSums{Residue{1}, Residue{p}};
                                                            },
                                                            [](std::uint64_t x)
                                                            {
                                                                const Residue value{x};
                                                                return PrimeSums{value, Residue::triangular(value)};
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
