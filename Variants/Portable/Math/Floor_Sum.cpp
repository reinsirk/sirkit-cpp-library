// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Floor_Sum.cpp
// 参考: https://nyaannyaan.github.io/library/math/floor-sum.hpp
// API仕様: https://atcoder.github.io/ac-library/production/document_ja/math.html
// 参考（一般化floor sumの応用）: https://atcoder.jp/contests/abc402/editorial/12688
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/floor_sum.md
//
// API一覧
// sum_floor_linear(n,m,a,b): i=0..n-1 の floor((a*i+b)/m) の総和。a,bは負でもよい。
// 0<=n<2^32、1<=m<2^32。ACLと同じく結果は2^64を法とする符号付き64ビット値。
// min_of_mod_of_linear(n,m,a,b): i=0..n-1 の (a*i+b) mod m の最小値。1<=n<2^32。
// 両方ともO(log(m+1))時間・O(1)領域。検査有効時、n,mが範囲外ならstd::invalid_argument。
//
// [同梱の床関数の重み付き和]
// [FloorSumMoments]
// sum, index_weighted, pairs: q_i=floor((a*i+b)/m)のΣq_i、Σi*q_i、Σq_i*(q_i-1)/2。
// sum_of_squares(): Σq_i^2をO(1)で返す。全ての値は法2^64の余り。
// floor_sum_moments(n,m,a,b): 0<=i<nの3つの総和。n,mはuint32_t、m>0。
// a,bは負も可。n=0なら全て0。O(log(m+1))時間・領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <algorithm>
#include <bit>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_FLOOR_SUM_MOMENTS_DEFINED
#define SIRKIT_FLOOR_SUM_MOMENTS_DEFINED

struct FloorSumMoments
{
    std::uint64_t sum{};
    std::uint64_t index_weighted{};
    std::uint64_t pairs{};

    [[nodiscard]] std::uint64_t sum_of_squares() const noexcept
    {
        return 2 * pairs + sum;
    }
};

namespace detail
{
inline std::uint64_t FloorMomentChooseTwo(std::int64_t value) noexcept
{
    const auto residue = static_cast<std::uint64_t>(value);
    if (value % 2 == 0)
    {
        return static_cast<std::uint64_t>(value / 2) * (residue - 1);
    }
    return residue * static_cast<std::uint64_t>((value - 1) / 2);
}

inline std::uint64_t FloorMomentChooseThree(std::uint64_t n) noexcept
{
    if (n < 3)
    {
        return 0;
    }
    auto a = n;
    auto b = n - 1;
    auto c = n - 2;
    if (a % 2 == 0)
    {
        a /= 2;
    }
    else
    {
        b /= 2;
    }
    if (a % 3 == 0)
    {
        a /= 3;
    }
    else if (b % 3 == 0)
    {
        b /= 3;
    }
    else
    {
        c /= 3;
    }
    return a * b * c;
}

inline std::pair<std::int64_t, std::uint64_t> FloorMomentDivide(std::int64_t value, std::uint32_t modulus) noexcept
{
    auto div = value / modulus;
    auto rem = value % modulus;
    if (rem < 0)
    {
        --div;
        rem += modulus;
    }
    return {div, static_cast<std::uint64_t>(rem)};
}

inline FloorSumMoments FloorMoments(std::uint64_t n, std::uint32_t modulus, std::int64_t a, std::int64_t b) noexcept
{
    const auto [quotient_a, slope] = FloorMomentDivide(a, modulus);
    const auto [quotient_b, intercept] = FloorMomentDivide(b, modulus);
    const auto index_sum = n * (n - 1) / 2;
    const auto index_pairs = FloorMomentChooseThree(n);
    const auto index_squares = 2 * index_pairs + index_sum;

    const auto height = (slope * (n - 1) + intercept) / modulus;
    FloorSumMoments reduced;
    if (height != 0)
    {
        // j=0..height-1に対し、q_i>=j+1となる最小のiを求める。
        const auto threshold = modulus + slope - intercept - 1;
        const auto transposed = FloorMoments(height, static_cast<std::uint32_t>(slope), modulus,
                                             static_cast<std::int64_t>(threshold));
        reduced.sum = n * height - transposed.sum;
        reduced.index_weighted = index_sum * height - transposed.pairs;
        reduced.pairs = n * (height * (height - 1) / 2) - transposed.index_weighted;
    }

    // 捨てた整数部分A*i+Bを戻す。C(u+v,2)=C(u,2)+C(v,2)+uv。
    const auto linear_a = static_cast<std::uint64_t>(quotient_a);
    const auto linear_b = static_cast<std::uint64_t>(quotient_b);
    const auto linear_pairs = linear_a * linear_a * index_pairs +
                              (FloorMomentChooseTwo(quotient_a) + linear_a * linear_b) * index_sum +
                              FloorMomentChooseTwo(quotient_b) * n;
    return {reduced.sum + linear_a * index_sum + linear_b * n,
            reduced.index_weighted + linear_a * index_squares + linear_b * index_sum,
            reduced.pairs + linear_a * reduced.index_weighted + linear_b * reduced.sum + linear_pairs};
}
}

inline FloorSumMoments floor_sum_moments(std::uint32_t n, std::uint32_t m, std::int64_t a, std::int64_t b)
{
    if (m == 0)
    {
        throw std::invalid_argument("floor_sum_moments: positive modulus required");
    }
    if (n == 0)
    {
        return {};
    }
    return detail::FloorMoments(n, m, a, b);
}
#endif

#ifndef SIRKIT_FLOOR_SUM_DEFINED
#define SIRKIT_FLOOR_SUM_DEFINED

inline std::int64_t sum_floor_linear(std::int64_t n, std::int64_t m, std::int64_t a, std::int64_t b)
{
#ifndef SKIP_RUNTIME_CHECKS
    constexpr std::int64_t kLimit = std::int64_t{1} << 32;
    if (n < 0 || n >= kLimit || m <= 0 || m >= kLimit)
    {
        throw std::invalid_argument("sum_floor_linear: n or m");
    }
#endif
    if (n == 0)
    {
        return 0;
    }
    const auto count = static_cast<std::uint64_t>(n);
    const auto triangular = count * (count - 1) / 2;
    std::uint64_t sum = 0;
    if (a < 0)
    {
        const auto remainder = a % m;
        const auto quotient = a / m;
        sum += triangular * static_cast<std::uint64_t>(quotient - (remainder != 0));
        a = remainder == 0 ? 0 : remainder + m;
    }
    if (b < 0)
    {
        const auto remainder = b % m;
        const auto quotient = b / m;
        sum += count * static_cast<std::uint64_t>(quotient - (remainder != 0));
        b = remainder == 0 ? 0 : remainder + m;
    }
    auto length = count;
    auto modulus = static_cast<std::uint64_t>(m);
    auto slope = static_cast<std::uint64_t>(a);
    auto offset = static_cast<std::uint64_t>(b);
    while (true)
    {
        if (slope >= modulus)
        {
            sum += (length * (length - 1) / 2) * (slope / modulus);
            slope %= modulus;
        }
        if (offset >= modulus)
        {
            sum += length * (offset / modulus);
            offset %= modulus;
        }
        const auto limit = slope * length + offset;
        if (limit < modulus)
        {
            break;
        }
        length = limit / modulus; // 格子点を横方向から数え直す。
        offset = limit % modulus;
        std::swap(modulus, slope);
    }
    return std::bit_cast<std::int64_t>(sum);
}

inline std::int64_t min_of_mod_of_linear(std::int64_t n, std::int64_t m, std::int64_t a, std::int64_t b)
{
#ifndef SKIP_RUNTIME_CHECKS
    constexpr std::int64_t kLimit = std::int64_t{1} << 32;
    if (n <= 0 || n >= kLimit || m <= 0 || m >= kLimit)
    {
        throw std::invalid_argument("min_of_mod_of_linear: n or m");
    }
#endif
    const auto normalize = [](std::int64_t x, std::int64_t modulus)
    {
        x %= modulus;
        return static_cast<std::uint64_t>(x < 0 ? x + modulus : x);
    };
    auto length = static_cast<std::uint64_t>(n);
    auto modulus = static_cast<std::uint64_t>(m);
    auto slope = normalize(a, m);
    auto offset = normalize(b, m);
    auto minimum = offset;
    while (minimum != 0 && slope != 0)
    {
        if (slope * 2 > modulus) // 逆から走査して次の法を半分以下にする。
        {
            offset = (slope * (length - 1) + offset) % modulus;
            slope = modulus - slope;
        }
        minimum = std::min(minimum, offset);
        const auto wraps = (slope * (length - 1) + offset) / modulus;
        if (wraps == 0)
        {
            break;
        }
        const auto reverse_step = (slope - modulus % slope) % slope; // 次の法は slope。
        length = wraps;
        offset = (offset % slope + reverse_step) % slope; // y回目の折り返しは (offset - modulus*y) mod slope。
        modulus = slope;
        slope = reverse_step;
        minimum = std::min(minimum, offset);
    }
    return static_cast<std::int64_t>(minimum);
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
