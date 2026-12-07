// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <cstdint>
#include <stdexcept>

#ifndef SIRKIT_VERIFY_DIRICHLET_RESIDUE_DEFINED
#define SIRKIT_VERIFY_DIRICHLET_RESIDUE_DEFINED

class VerifyDirichletResidue
{
    static constexpr std::uint32_t kModulus = 998244353;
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
    // Keep normalized Montgomery residues so two raw products fit below P*2^32.
    VerifyDirichletResidue(std::uint64_t value = 0)
    {
        const auto product = reduce(value % kModulus * kRadixSquared);
        value_ = std::min(product, product - kModulus);
    }

    VerifyDirichletResidue &operator+=(VerifyDirichletResidue other)
    {
        const auto sum = value_ + other.value_;
        value_ = std::min(sum, sum - kModulus);
        return *this;
    }

    VerifyDirichletResidue &operator-=(VerifyDirichletResidue other)
    {
        const auto difference = value_ - other.value_;
        value_ = std::min(difference, difference + kModulus);
        return *this;
    }

    friend VerifyDirichletResidue operator+(VerifyDirichletResidue left, VerifyDirichletResidue right)
    {
        return left += right;
    }

    friend VerifyDirichletResidue operator-(VerifyDirichletResidue left, VerifyDirichletResidue right)
    {
        return left -= right;
    }

    friend VerifyDirichletResidue operator*(VerifyDirichletResidue left, VerifyDirichletResidue right)
    {
        const auto product = reduce(std::uint64_t{left.value_} * right.value_);
        left.value_ = std::min(product, product - kModulus);
        return left;
    }

    class DirichletProductSum
    {
        static constexpr auto cut = std::uint64_t{kModulus} << 32;
        std::uint64_t value_ = 0;
    public:
        // Reducing by P*2^32 preserves the accumulated product modulo P.
        void add(VerifyDirichletResidue a, VerifyDirichletResidue b, VerifyDirichletResidue c, VerifyDirichletResidue d)
        {
            const auto combined = value_ + std::uint64_t{a.value_} * b.value_ + std::uint64_t{c.value_} * d.value_;
            value_ = combined < cut ? combined : combined - cut;
        }
        VerifyDirichletResidue finish() const
        {
            VerifyDirichletResidue result;
            const auto product = reduce(value_);
            result.value_ = std::min(product, product - kModulus);
            return result;
        }
    };

    friend bool operator==(VerifyDirichletResidue, VerifyDirichletResidue) = default;

    friend VerifyDirichletResidue operator/(VerifyDirichletResidue value, VerifyDirichletResidue denominator)
    {
        if (denominator.value_ == 0)
        {
            throw std::domain_error("verification field: zero divisor");
        }
        for (auto exponent = kModulus - 2; exponent != 0; exponent >>= 1)
        {
            if (exponent & 1)
            {
                value = value * denominator;
            }
            denominator = denominator * denominator;
        }
        return value;
    }

    [[nodiscard]] std::uint32_t get() const
    {
        const auto canonical = reduce(value_);
        return std::min(canonical, canonical - kModulus);
    }
};
#endif
