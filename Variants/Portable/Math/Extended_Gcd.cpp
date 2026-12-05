// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Extended_Gcd.cpp
// 参考（拡張Euclidの互除法）: https://info.atcoder.jp/entry/algorithm_lectures/euclidean_algorithm
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/extended_gcd.md
//
// API一覧
// extended_gcd(int64_t a,int64_t b): a*x+b*y=gcdを満たすExtendedGcdResult{gcd,x,y}。
// gcdはuint64_t、x,yはint64_t。負数とINT64_MINに対応。両方0なら{0,0,0}。
// m=min(|a|,|b|)に対しO(1+log(m+1))時間・O(1)領域。constexpr、noexcept。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <bit>
#include <cstdint>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_EXTENDED_GCD_DEFINED
#define SIRKIT_EXTENDED_GCD_DEFINED

struct ExtendedGcdResult
{
    std::uint64_t gcd;
    std::int64_t x;
    std::int64_t y;
};

[[nodiscard]] inline constexpr ExtendedGcdResult extended_gcd(std::int64_t a, std::int64_t b) noexcept
{
    const auto magnitude = [](std::int64_t value)
    {
        const auto bits = static_cast<std::uint64_t>(value);
        return value < 0 ? std::uint64_t{0} - bits : bits;
    };
    auto previous = magnitude(a);
    auto current = magnitude(b);
    if (previous == 0 && current == 0)
    {
        return {};
    }
    // 余りを作る係数を 2^64 の剰余で持つ。返す係数は int64_t の範囲に収まる。
    std::uint64_t previous_x = 1, previous_y = 0;
    std::uint64_t x = 0, y = 1;
    while (current != 0)
    {
        const auto quotient = previous / current;
        const auto remainder = previous % current;
        const auto next_x = previous_x - quotient * x;
        const auto next_y = previous_y - quotient * y;
        previous = current;
        current = remainder;
        previous_x = x;
        previous_y = y;
        x = next_x;
        y = next_y;
    }
    const auto signed_x = a < 0 ? std::uint64_t{0} - previous_x : previous_x;
    const auto signed_y = b < 0 ? std::uint64_t{0} - previous_y : previous_y;
    return {previous, std::bit_cast<std::int64_t>(signed_x), std::bit_cast<std::int64_t>(signed_y)};
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
