// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Floor_Sum_Sqrt.cpp
// 参考（床関数の和の相反関係）: https://atcoder.jp/contests/abc488/editorial/30231
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/floor_sum_sqrt.md
//
// API一覧
// sum_floor_sqrt(n,a): i=1..n の floor(i√a) の和を返す。uint64_tを超えるとstd::overflow_error。
// sum_floor_sqrt_mod(n,a,modulus): 同じ和を正のmodulusで割った余り。0で割るとstd::invalid_argument。
// 引数は全てuint32_t。どちらもO(log(n+2))時間・O(1)追加領域。切り捨ては整数演算で確定する。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
namespace detail
{
#ifndef SIRKIT_FLOOR_SUM_SQRT_SCALED_DEFINED
#define SIRKIT_FLOOR_SUM_SQRT_SCALED_DEFINED

// floor(2^32 √a) は48ビットに収まる。
inline constexpr std::uint64_t FloorSumSqrtScaled(std::uint32_t a) noexcept
{
    if !consteval
    {
#if defined(__SIZEOF_INT128__) && (defined(__GNUC__) || defined(__clang__)) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        if constexpr (std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::digits >= 53)
        {
            // 真値を挟む両整数を表せるので、丸めで1大きくなった場合だけ戻す。
            const auto estimate = static_cast<std::uint64_t>(std::sqrt(static_cast<double>(a)) * 0x1p32);
            const auto square = static_cast<__uint128_t>(estimate) * estimate;
            return estimate - (square > (static_cast<__uint128_t>(a) << 64));
        }
#endif
    }
    std::uint64_t r = 0;
    for (std::uint64_t bit = 1U << 15; bit != 0; bit >>= 1)
    {
        const auto candidate = r + bit;
        if (candidate * candidate <= a)
        {
            r = candidate;
        }
    }
    auto remainder = a - r * r;
    if (remainder == 0)
    {
        return r << 32;
    }

    // √a の小数部を2進で32桁求める。次の桁が1なら (2s+1)^2 - (2s)^2 を引く。
    auto scaled = r;
    for (int i = 0; i < 32; ++i)
    {
        scaled *= 2;
        remainder *= 4;
        const auto difference = 2 * scaled + 1;
        if (remainder >= difference)
        {
            remainder -= difference;
            ++scaled;
        }
    }
    return scaled;
}
#endif

#ifndef SIRKIT_FLOOR_SUM_SQRT_PARTS_DEFINED
#define SIRKIT_FLOOR_SUM_SQRT_PARTS_DEFINED

// r = floor(√a) と、Σ floor(i(√a-r)) に分ける。後者は n(n-1)/2 以下。
inline constexpr std::pair<std::uint64_t, std::uint64_t> FloorSumSqrtParts(std::uint64_t n, std::uint32_t a) noexcept
{
    const auto scaled = FloorSumSqrtScaled(a);
    const auto r = static_cast<std::uint32_t>(scaled >> 32);
    const auto fraction = static_cast<std::uint32_t>(scaled);
    const auto delta = a - r * r;
    if (delta == 0)
    {
        return {r, 0};
    }

    // x = (√a-b)/c。各段で x を 1/x の小数部に置き換える。
    std::uint32_t b = r, c = 1;
    std::uint64_t sum = 0;
    bool add = true;
    while (n != 0)
    {
        // floor(n(√a-r)) は t-1 または t。n√a と nr+t の大小で決める。
        const auto t = ((n * fraction) >> 32) + 1;
#if defined(__SIZEOF_INT128__) && (defined(__GNUC__) || defined(__clang__)) && !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC)
        const auto threshold = static_cast<__uint128_t>(n * r + t);
        const bool take = threshold * threshold <= static_cast<__uint128_t>(n * n) * a;
#else
        // t^2 <= n(nΔ-2rt) と同値。1 <= t <= n なので t^2 も64ビットに収まる。
        const bool take = (t * t - 1) / n + 2 * r * t < n * delta;
#endif
        auto k = t - !take;
        // a = r²+1 なら 1/x = 2r+x なので b=r, c=1 のまま。
        std::uint32_t quotient = 2 * r;
        if (delta != 1)
        {
            k = ((r - b) * n + k) / c;
            c = (a - b * b) / c;
            quotient = (r + b) / c;
            b = quotient * c - b;
        }
        const auto term = n * k - k * (k + 1) / 2 * quotient;
        sum = add ? sum + term : sum - term;
        add = !add;
        n = k;
    }
    return {r, sum};
}
#endif
}

#ifndef SIRKIT_SUM_FLOOR_SQRT_DEFINED
#define SIRKIT_SUM_FLOOR_SQRT_DEFINED
[[nodiscard]] inline constexpr std::uint64_t sum_floor_sqrt(std::uint32_t n, std::uint32_t a)
{
    const auto [root, rest] = detail::FloorSumSqrtParts(n, a);
    const auto triangle = std::uint64_t{n} * (std::uint64_t{n} + 1) / 2;
    if (root != 0 && triangle > (std::numeric_limits<std::uint64_t>::max() - rest) / root)
    {
        throw std::overflow_error("sum_floor_sqrt: sum exceeds uint64_t");
    }
    return root * triangle + rest;
}
#endif

#ifndef SIRKIT_SUM_FLOOR_SQRT_MOD_DEFINED
#define SIRKIT_SUM_FLOOR_SQRT_MOD_DEFINED
[[nodiscard]] inline constexpr std::uint32_t sum_floor_sqrt_mod(std::uint32_t n, std::uint32_t a, std::uint32_t modulus)
{
    if (modulus == 0)
    {
        throw std::invalid_argument("sum_floor_sqrt_mod: zero modulus");
    }
    const auto [root, rest] = detail::FloorSumSqrtParts(n, a);
    const auto triangle = std::uint64_t{n} * (std::uint64_t{n} + 1) / 2;
    return static_cast<std::uint32_t>((root * (triangle % modulus) + rest) % modulus);
}
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
