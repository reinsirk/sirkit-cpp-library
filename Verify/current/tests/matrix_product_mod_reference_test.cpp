// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Matrix.cpp"

#include <cassert>
#include <random>

namespace
{
using sirkit::Matrix;
using sirkit::MatrixProductMod;
using Residue = std::uint32_t;

template <Residue Mod>
void check(std::size_t rows, std::size_t inner, std::size_t columns, bool largest = false)
{
    Matrix<Residue> a(rows, inner), b(inner, columns);
    std::mt19937 random(763897);
    for (auto values : {a.values(), b.values()})
    {
        for (auto &value : values)
        {
            value = largest ? Mod - 1 : random() % Mod;
        }
    }
    const auto product = MatrixProductMod<Mod>(a, b);
    assert(product.rows() == rows && product.cols() == columns);
    for (std::size_t i = 0; i < rows; ++i)
    {
        for (std::size_t j = 0; j < columns; ++j)
        {
            Residue expected = 0;
            for (std::size_t k = 0; k < inner; ++k)
            {
                const auto term = std::uint64_t{a(i, k)} * b(k, j) % Mod;
                expected = (term + expected) % Mod;
            }
            assert(product(i, j) == expected);
        }
    }
}

template <Residue Mod>
void check_large_square(std::size_t n)
{
    Matrix<Residue> a(n, n), b(n, n);
    std::mt19937 random(76541);
    for (auto &value : b.values())
    {
        value = random() % Mod;
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        a(i, i) = Mod - 1;
        a(i, (i + n / 2) % n) = Mod - 2;
    }
    const auto product = MatrixProductMod<Mod>(a, b);
    for (std::size_t i = 0; i < n; ++i)
    {
        for (std::size_t j = 0; j < n; ++j)
        {
            const auto b1 = std::uint64_t{b((i + n / 2) % n, j)};
            assert((std::uint64_t{product(i, j)} + b(i, j) + 2 * b1) % Mod == 0);
        }
    }
}

#ifndef SKIP_RUNTIME_CHECKS
void reject(const Matrix<Residue> &a, const Matrix<Residue> &b)
{
    try
    {
        (void)MatrixProductMod<11>(a, b);
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
}
#endif
}

int main()
{
    check<1>(2, 9, 17);
    check<6>(3, 0, 4);
    check<6>(0, 5, 4);
    check<6>(2, 3, 0);
    check<998244353>(3, 7, 16);
    check<998244353>(3, 18, 7);
    check<998244353>(1, 18, 16, true);
    check<998244353>(5, 1027, 33);
    check<998244353>(3, 1029, 25, true);
    check<2>(4, 521, 16);
    check<0xffffffffU>(3, 513, 11, true);
    check<0x80000000U>(3, 19, 9);
    check_large_square<0x80000000U>(512);
    check_large_square<998244353>(513);
#ifndef SKIP_RUNTIME_CHECKS
    reject(Matrix<Residue>(1, 2), Matrix<Residue>(3, 1));
    reject(Matrix<Residue>{{11}}, Matrix<Residue>{{1}});
    reject(Matrix<Residue>{{1}}, Matrix<Residue>{{11}});
#endif
}
