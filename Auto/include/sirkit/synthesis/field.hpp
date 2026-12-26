// SPDX-License-Identifier: CC0-1.0
#pragma once

#include <Math/ModInt.cpp>
#include <cstdint>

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
    requires(detail::prime_modulus(Mod))
using PrimeField = sirkit::StaticModInt<Mod>;

} // namespace sirkit::synthesis
