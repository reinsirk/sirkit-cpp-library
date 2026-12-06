// SPDX-License-Identifier: CC0-1.0
#pragma once

#include <concepts>
#include <cstdint>
#include <stdexcept>

namespace sirkit::synthesis {

namespace detail {

constexpr bool prime_modulus(std::uint32_t modulus)
{
    if (modulus < 2) return false;
    for (std::uint32_t divisor = 2; divisor <= modulus / divisor; ++divisor) {
        if (modulus % divisor == 0) return false;
    }
    return true;
}

} // namespace detail

template<std::uint32_t Mod>
class PrimeField {
    static_assert(detail::prime_modulus(Mod), "PrimeField requires a prime modulus");

public:
    static constexpr std::uint32_t modulus = Mod;

    constexpr PrimeField() = default;

    template<std::integral Integer>
    constexpr PrimeField(Integer input)
    {
        static_assert(sizeof(Integer) <= sizeof(std::uint64_t), "PrimeField requires at most 64-bit integers");
        if constexpr (std::signed_integral<Integer>) {
            const auto remainder = static_cast<std::int64_t>(input) % modulus;
            value_ = static_cast<std::uint32_t>(remainder < 0 ? remainder + modulus : remainder);
        } else {
            value_ = static_cast<std::uint32_t>(static_cast<std::uint64_t>(input) % modulus);
        }
    }

    [[nodiscard]] constexpr std::uint32_t value() const { return value_; }

    constexpr PrimeField& operator+=(PrimeField other)
    {
        const auto sum = std::uint64_t{value_} + other.value_;
        value_ = static_cast<std::uint32_t>(sum < modulus ? sum : sum - modulus);
        return *this;
    }

    constexpr PrimeField& operator-=(PrimeField other)
    {
        value_ = value_ < other.value_ ? modulus - (other.value_ - value_) : value_ - other.value_;
        return *this;
    }

    constexpr PrimeField& operator*=(PrimeField other)
    {
        value_ = static_cast<std::uint32_t>((std::uint64_t{value_} * other.value_) % modulus);
        return *this;
    }

    constexpr PrimeField& operator/=(PrimeField other)
    {
        if (other.value_ == 0) throw std::domain_error("division by zero in PrimeField");
        return *this *= other.pow(modulus - 2);
    }

    [[nodiscard]] constexpr PrimeField pow(std::uint64_t exponent) const
    {
        PrimeField result{1};
        PrimeField base = *this;
        while (exponent != 0) {
            if (exponent & 1) result *= base;
            base *= base;
            exponent >>= 1;
        }
        return result;
    }

    friend constexpr PrimeField operator+(PrimeField lhs, PrimeField rhs) { return lhs += rhs; }
    friend constexpr PrimeField operator-(PrimeField lhs, PrimeField rhs) { return lhs -= rhs; }
    friend constexpr PrimeField operator*(PrimeField lhs, PrimeField rhs) { return lhs *= rhs; }
    friend constexpr PrimeField operator/(PrimeField lhs, PrimeField rhs) { return lhs /= rhs; }
    friend constexpr PrimeField operator-(PrimeField value) { return PrimeField{} - value; }
    friend constexpr bool operator==(PrimeField, PrimeField) = default;

private:
    std::uint32_t value_ = 0;
};

} // namespace sirkit::synthesis
