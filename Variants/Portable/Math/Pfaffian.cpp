// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Pfaffian.cpp
// 参考: M. Wimmer, Efficient numerical computation of the Pfaffian for dense and banded skew-symmetric matrices
// (https://arxiv.org/abs/1102.3440) の合同変換。有限体上のコードは独自実装。
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/pfaffian.md
//
// API一覧
// pfaffian_mod<Prime=998244353>(matrix): 素数Primeを法とする交代行列のパフィアンを求める。
// D×Dのvector<vector<uint32_t>>を渡す。各要素は[0,Prime)、対角は0、A[i][j]=-A[j][i] mod Prime。
// D=0なら1、奇数なら0。通常版で形・値・交代条件が不正ならinvalid_argument。
// O(D³)時間、行列を含めO(D²)領域。元の行列を使わない場合はstd::moveで渡せる。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PFAFFIAN_DEFINED
#define SIRKIT_PFAFFIAN_DEFINED

namespace detail
{
consteval bool PfaffianPrime(std::uint32_t value)
{
    if (value % 2 == 0)
    {
        return value == 2;
    }
    for (std::uint32_t divisor = 3; divisor <= value / divisor; divisor += 2)
    {
        if (value % divisor == 0)
        {
            return false;
        }
    }
    return value > 1;
}
} // namespace detail

template <std::uint32_t Prime = 998244353>
std::uint32_t pfaffian_mod(std::vector<std::vector<std::uint32_t>> matrix)
{
    static_assert(detail::PfaffianPrime(Prime), "pfaffian_mod: modulus must be prime");
    const auto n = matrix.size();
    const auto negate = [](std::uint32_t value) -> std::uint32_t
    {
        return value == 0 ? 0 : Prime - value;
    };
#ifndef SKIP_RUNTIME_CHECKS
    for (const auto &row : matrix)
    {
        if (row.size() != n)
        {
            throw std::invalid_argument("pfaffian_mod: expected a square matrix");
        }
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        if (matrix[i][i] != 0)
        {
            throw std::invalid_argument("pfaffian_mod: diagonal must be zero");
        }
        for (std::size_t j = i + 1; j < n; ++j)
        {
            if (matrix[i][j] >= Prime || matrix[j][i] != negate(matrix[i][j]))
            {
                throw std::invalid_argument("pfaffian_mod: expected alternating residues");
            }
        }
    }
#endif
    if (n % 2 != 0)
    {
        return 0;
    }

    const auto multiply = [](std::uint32_t a, std::uint32_t b)
    {
        return static_cast<std::uint32_t>((std::uint64_t{a} * b) % Prime);
    };
    std::uint32_t result = 1;
    for (std::size_t first = 0; first < n; first += 2)
    {
        const std::size_t second = first + 1;
        std::size_t pivot_column = second;
        while (pivot_column < n && matrix[first][pivot_column] == 0)
        {
            ++pivot_column;
        }
        if (pivot_column == n)
        {
            return 0;
        }
        if (pivot_column != second)
        {
            // 下三角は更新しない。交換で対角線を越える成分だけ符号を反転する。
            std::swap(matrix[first][second], matrix[first][pivot_column]);
            auto &a = matrix[second];
            auto &b = matrix[pivot_column];
            std::swap(a, b);
            for (std::size_t i = second + 1; i < pivot_column; ++i)
            {
                a[i] = negate(matrix[i][pivot_column]);
                matrix[i][pivot_column] = negate(b[i]);
            }
            a[pivot_column] = negate(b[pivot_column]);
            result = negate(result);
        }

        const auto &top = matrix[first];
        const auto &bottom = matrix[second];
        const auto pivot = top[second];
        result = multiply(result, pivot);
        std::uint32_t inverse = 1;
        for (std::uint32_t base = pivot, power = Prime - 2; power != 0; power >>= 1)
        {
            if ((power & 1u) != 0)
            {
                inverse = multiply(inverse, base);
            }
            base = multiply(base, base);
        }

        // 先頭の2×2交代ブロックを消去し、残る主小行列をSchur補で置き換える。
        for (std::size_t i = second + 1; i < n; ++i)
        {
            if (top[i] == 0 && bottom[i] == 0)
            {
                continue;
            }
            auto &row = matrix[i];
            if constexpr (Prime != 2 && Prime < (1u << 30))
            {
                // R=2^32。係数だけをR倍し、2積の和を一度のMontgomery還元で戻す。
                constexpr auto negative_inverse = [] {
                    std::uint32_t x = 1;
                    for (int bit = 1; bit < 32; bit *= 2)
                    {
                        x *= 2u - Prime * x;
                    }
                    return 0u - x;
                }();
                const auto scaled = static_cast<std::uint32_t>((std::uint64_t{inverse} << 32) % Prime);
                const auto a = multiply(bottom[i], scaled);
                const auto b = negate(multiply(top[i], scaled));
                for (std::size_t j = i + 1; j < n; ++j)
                {
                    const auto sum = std::uint64_t{a} * top[j] + std::uint64_t{b} * bottom[j];
                    const std::uint32_t q = static_cast<std::uint32_t>(sum) * negative_inverse;
                    // sum < 2P² < RP/2。加算後も64ビットに収まり、更新値は3P未満。
                    const auto value = row[j] + static_cast<std::uint32_t>((sum + std::uint64_t{q} * Prime) >> 32);
                    const auto reduced = value >= Prime ? value - Prime : value;
                    row[j] = reduced >= Prime ? reduced - Prime : reduced;
                }
            }
            else
            {
                const auto factor_top = multiply(top[i], inverse);
                const auto factor_bottom = multiply(bottom[i], inverse);
                for (std::size_t j = i + 1; j < n; ++j)
                {
                    const auto add = std::uint64_t{factor_bottom} * top[j] + row[j];
                    const auto sub = std::uint64_t{factor_top} * bottom[j];
                    // 両辺ともP²未満。負の差は符号なしの周回を利用してP²を補う。
                    constexpr auto square = std::uint64_t{Prime} * Prime;
                    const auto value = (add - sub) + (add < sub ? square : 0);
                    row[j] = static_cast<std::uint32_t>(value % Prime);
                }
            }
        }
    }
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
