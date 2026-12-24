// SPDX-License-Identifier: CC0-1.0
#include "Math/Matrix_Power.cpp"
#include "Math/Matrix.cpp"
#include "Math/Matrix_Power.cpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <random>
#include <span>
#include <stdexcept>
#include <vector>

namespace
{
using Value = std::uint32_t;
using Wide = std::uint64_t;
using Mat = sirkit::Matrix<Value>;
using Row = std::vector<Value>;
constexpr Value kMod = 998244353;
constexpr auto kMax = std::numeric_limits<Wide>::max();

void Require(bool condition)
{
    if (!condition)
    {
        std::abort();
    }
}

// Reduce immediately after every multiply and add, including when Mod = UINT32_MAX.
Mat Product(const Mat &a, const Mat &b, Value modulus)
{
    Mat result(a.rows(), b.cols());
    for (std::size_t i = 0; i < a.rows(); ++i)
    {
        for (std::size_t k = 0; k < a.cols(); ++k)
        {
            for (std::size_t j = 0; j < b.cols(); ++j)
            {
                const Wide x = static_cast<Wide>(a(i, k)) * b(k, j) + result(i, j);
                result(i, j) = static_cast<Value>(x % modulus);
            }
        }
    }
    return result;
}

Mat Reference(Mat a, Wide k, Value modulus)
{
    Mat result(a.rows(), a.rows());
    for (std::size_t i = 0; i < a.rows(); ++i)
    {
        result(i, i) = 1 % modulus;
    }
    while (k)
    {
        if (k & 1)
        {
            result = Product(result, a, modulus);
        }
        k >>= 1;
        if (k)
        {
            a = Product(a, a, modulus);
        }
    }
    return result;
}

template <Value Mod = kMod>
void Check(const Mat &a, Wide exponent, const Row &x)
{
    const Mat original = a;
    const Row saved = x;
    const auto expected = Reference(a, exponent, Mod);
    const auto y = Product(expected, Mat(x.size(), 1, x), Mod);
    Require(sirkit::MatrixPowerMod<Mod>(a, exponent) == expected);
    const auto actual = sirkit::MatrixPowerApplyMod<Mod>(a, exponent, x);
    Require(actual == Row(y.values().begin(), y.values().end()));
    Require(a == original && x == saved);
}

void AllBinary()
{
    for (std::size_t n = 1; n <= 3; ++n)
    {
        for (unsigned bits = 0; bits < (1U << (n * n)); ++bits)
        {
            Mat a(n, n);
            for (std::size_t i = 0; i < a.size(); ++i)
            {
                a.values()[i] = (bits >> i) & 1U;
            }
            Row x(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                x[i] = (bits >> (i * n + i)) & 1U;
            }
            Check<2>(a, 63, x);
        }
    }
}

template <Value Mod>
void RandomCases(std::mt19937_64 &random, int trials)
{
    constexpr std::array<Wide, 16> powers{0,   1, 2, 3, 4, 5, 7, 8, 14, 15, 16, 31, 32, 63, Wide{1} << 63,
                                          kMax};
    for (int i = 0; i < trials; ++i)
    {
        auto n = static_cast<std::size_t>(random() % 11 + 1);
        Mat a(n, n);
        Row x(n);
        for (auto &v : a.values())
        {
            v = static_cast<Value>(random() % Mod);
        }
        for (auto &v : x)
        {
            v = static_cast<Value>(random() % Mod);
        }
        const auto k = i < static_cast<int>(powers.size()) ? powers[i] : random();
        Check<Mod>(a, k, x);
    }
}

void Boundaries()
{
    Check({}, 0, {});
    Check({}, 101, {});
    Check<1>({{0, 0}, {0, 0}}, 0, {0, 0});
    Check<1>({{0, 0}, {0, 0}}, kMax, {0, 0});
    Check({{0}}, 0, {1});
    Check({{2}}, kMax, {kMod - 1});
    Check({{0, 3, 0}, {0, 0, 5}, {0, 0, 0}}, 128, {4, 6, 8});
    Check<8>({{0, 6, 0}, {0, 0, 2}, {5, 0, 0}}, kMax, {4, 7, 3});
    Check({{2, 1}, {0, 2}}, 59, {0, 0});
    Check({{0, 1}, {1, 1}}, kMax, {1, 0});
    constexpr Value near = std::numeric_limits<Value>::max() - 1;
    Check<near + 1>({{near, near}, {near, near}}, kMax, {near, near});
    // Repeated companion blocks, interleaved pivots, and a nonzero tail.
    Mat blocks(27, 27);
    for (std::size_t j = 0; j < blocks.rows(); ++j)
    {
        blocks(j, j) = j % 4;
        if (j >= 9)
        {
            blocks(j, j - 9) = 1;
        }
    }
    Check(blocks, kMax, Row(blocks.rows(), 3));
    // Target the chosen starting rows in the two orientations independently.
    Check({{516534773, 446879352, 571403599, 0, 0, 0},
           {222132492, 92767696, 958286442, 0, 0, 0},
           {633030587, 947078113, 388941884, 0, 0, 0},
           {0, 0, 0, 438117621, 629182350, 484370423},
           {0, 0, 0, 120148848, 449144016, 877731172},
           {0, 0, 0, 648375408, 946301899, 110982719}},
          (Wide{1} << 59) - 1, {1, 2, 3, 4, 5, 6});
    // More than 16 products close to 2^60 in a row, with and without a scalar tail.
    std::mt19937_64 random(0xc3586b01);
    for (std::size_t n : {11, 12, 13, 16, 23, 24, 25, 32, 37})
    {
        Mat a(n, n);
        for (auto &value : a.values())
        {
            value = kMod - 1 - static_cast<Value>(random() % 7);
        }
        Check(a, kMax, Row(n, kMod - 1));
        if (n == 37)
        {
            Check(a, 31, Row(n, kMod - 2));
        }
    }
    // Cross each accumulation boundary at the largest prime below 2^30.
    constexpr Value near_limit = 1073741789;
    for (std::size_t n : {15, 16, 17, 31, 32, 33})
    {
        Mat a(n, n);
        for (auto &value : a.values())
        {
            value = near_limit - 1 - static_cast<Value>(random() % 7);
        }
        Check<near_limit>(a, kMax, Row(n, near_limit - 1));
        Row sparse(n);
        sparse[0] = 1;
        sparse[n - 2] = near_limit - 1;
        Check<near_limit>(a, 63, sparse);
    }
    // For a composite modulus, compare the dot-product block and its tail to scalar products.
    for (std::size_t n : {15, 16, 17})
    {
        Mat a(n, n);
        for (auto &value : a.values())
        {
            value = (1U << 30) - 1 - static_cast<Value>(random() % 11);
        }
        Check<1U << 30>(a, kMax, Row(n, (1U << 30) - 1));
        for (auto &value : a.values())
        {
            value += 1U << 30;
        }
        Check<1U << 31>(a, (Wide{1} << 63) + 7, Row(n, (1U << 31) - 1));
    }
}

#ifndef SKIP_RUNTIME_CHECKS
template <class Run>
void Reject(Run run)
{
    try
    {
        run();
    }
    catch (const std::invalid_argument &)
    {
        return;
    }
    std::abort();
}
void Invalid()
{
    const Mat a{{0, 1}, {1, 1}};
    const Mat high{{0, 1}, {1, kMod}};
    const std::array<Value, 2> x{1, 2};
    Reject(
        []
        {
            sirkit::MatrixPowerMod(Mat(0, 1), 0);
        });
    Reject(
        [&]
        {
            sirkit::MatrixPowerMod(high, 1);
        });
    Reject(
        [&]
        {
            sirkit::MatrixPowerApplyMod(Mat(2, 3), 10, x);
        });
    Reject(
        [&]
        {
            sirkit::MatrixPowerApplyMod(high, 0, x);
        });
    Reject(
        [&]
        {
            sirkit::MatrixPowerApplyMod(a, 0, {});
        });
    Reject(
        [&]
        {
            sirkit::MatrixPowerApplyMod(a, 1, std::array<Value, 2>{0, kMod});
        });
}
#endif
}
int main()
{
    AllBinary();
    Boundaries();
    std::mt19937_64 random(0x3421658b);
    RandomCases<2>(random, 130);
    RandomCases<3>(random, 75);
    RandomCases<9>(random, 24);
    RandomCases<97>(random, 35);
    RandomCases<kMod>(random, 48);
    RandomCases<1000000007>(random, 22);
    RandomCases<2147483647>(random, 24);
    RandomCases<4294967295U>(random, 24);
#ifndef SKIP_RUNTIME_CHECKS
    Invalid();
#endif
}
