// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Integer_Root.cpp
// 参考（用途）: https://ei1333.github.io/library/math/number-theory/kth-root-integer.hpp.html
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/integer_root.md
//
// API一覧
// integer_kth_root(n,k): uint64_tのnに対し、x^k<=nを満たす最大の非負整数x。k>=1。
// O(1+ceil(log(n+2)/k)*log(k+1))時間・O(1)領域。近似から探し、整数演算で確定する。
// 検査有効時、k=0ならstd::invalid_argument。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_INTEGER_ROOT_DEFINED
#define SIRKIT_INTEGER_ROOT_DEFINED

namespace detail
{
inline bool IntegerRootProductPortable(std::uint64_t a, std::uint64_t b, std::uint64_t limit, std::uint64_t &product)
{
    if (a > limit / b)
    {
        return false;
    }
    product = a * b;
    return true;
}

inline bool IntegerRootProductAtMost(std::uint64_t a, std::uint64_t b, std::uint64_t limit, std::uint64_t &product)
{
#if defined(__GNUC__) || defined(__clang__)
    return !__builtin_mul_overflow(a, b, &product) && product <= limit;
#else
    return IntegerRootProductPortable(a, b, limit, product);
#endif
}

inline bool IntegerPowerAtMost(std::uint64_t base, unsigned exponent, std::uint64_t limit)
{
    std::uint64_t product = 1;
    while (true)
    {
        if ((exponent & 1) != 0)
        {
            if (!IntegerRootProductAtMost(product, base, limit, product))
            {
                return false;
            }
        }
        exponent >>= 1;
        if (exponent == 0)
        {
            return true;
        }
        if (!IntegerRootProductAtMost(base, base, limit, base))
        {
            return false;
        }
    }
}

template <class Float>
inline Float IntegerCubeRootEstimate(Float value)
{
    if constexpr (std::numeric_limits<Float>::is_iec559 && std::numeric_limits<Float>::digits == 53 &&
                  sizeof(Float) == sizeof(std::uint64_t))
    {
        // 正のbinary64を整数として読むと、指数と仮数を使ったlog2の近似になる。
        constexpr auto offset = std::uint64_t{1023} << 52;
        auto guess = std::bit_cast<Float>(std::bit_cast<std::uint64_t>(value) / 3 + 2 * offset / 3);
        for (int i = 0; i < 2; ++i)
        {
            const auto cube = guess * guess * guess;
            guess *= (2 * value + cube) / (value + 2 * cube);
        }
        return guess;
    }
    else
    {
        return std::cbrt(value);
    }
}

template <unsigned Fixed = 0>
inline std::uint64_t RefineIntegerRoot(std::uint64_t n, unsigned k, std::uint64_t guess, std::uint64_t upper)
{
    if constexpr (Fixed != 0)
    {
        k = Fixed;
    }
    std::uint64_t low = 1, high = upper;
    if (IntegerPowerAtMost(guess, k, n))
    {
        if (!IntegerPowerAtMost(guess + 1, k, n))
        {
            return guess;
        }
        low = guess + 1;
    }
    else
    {
        if (IntegerPowerAtMost(guess - 1, k, n))
        {
            return guess - 1;
        }
        high = guess - 1;
    }
    while (high - low > 1)
    {
        const auto middle = low + (high - low) / 2;
        if (IntegerPowerAtMost(middle, k, n))
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}
} // namespace detail

inline std::uint64_t integer_kth_root(std::uint64_t n, unsigned k)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (k == 0)
    {
        throw std::invalid_argument("integer_kth_root: positive exponent required");
    }
#endif
    if (n < 2 || k == 1)
    {
        return n;
    }
    const unsigned bits = std::bit_width(n);
    if (k >= bits)
    {
        return 1;
    }
    const unsigned upper_bits = (bits + k - 1) / k;
    const auto upper = std::uint64_t{1} << upper_bits;
    const double value = static_cast<double>(n);
    const auto clamp = [upper](double estimate)
    {
        return static_cast<std::uint64_t>(std::clamp(estimate, 1.0, static_cast<double>(upper - 1)));
    };
    if (k == 2)
    {
        return detail::RefineIntegerRoot<2>(n, k, clamp(std::sqrt(value)), upper);
    }
    if (k == 3)
    {
        return detail::RefineIntegerRoot<3>(n, k, clamp(detail::IntegerCubeRootEstimate(value)), upper);
    }
    return detail::RefineIntegerRoot(n, k, clamp(std::pow(value, 1.0 / static_cast<double>(k))), upper);
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
