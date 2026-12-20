// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/NTT.cpp"
#include "../../../Math/Multivariate_Convolution.cpp"
#include <cassert>
#include <random>

namespace
{
constexpr std::uint64_t kMod = 998244353;

std::vector<std::uint32_t> reference(const std::vector<std::size_t> &dims,
                                     const std::vector<std::uint32_t> &a,
                                     const std::vector<std::uint32_t> &b)
{
    std::vector<std::uint32_t> result(a.size());
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        for (std::size_t j = 0; j < a.size(); ++j)
        {
            bool retained = true;
            auto x = i, y = j;
            for (const auto dimension : dims)
            {
                if (x % dimension + y % dimension >= dimension)
                {
                    retained = false;
                    break;
                }
                x /= dimension;
                y /= dimension;
            }
            if (retained)
            {
                result[i + j] = static_cast<std::uint32_t>((result[i + j] + a[i] % kMod * (b[j] % kMod)) % kMod);
            }
        }
    }
    return result;
}

template <class Exception, class Operation>
void expect_error(Operation run)
{
    try
    {
        run();
        assert(false);
    }
    catch (const Exception &)
    {
    }
}
}

int main()
{
    using sirkit::multivariate_convolution;
    std::mt19937 random(12972);
    for (const std::vector<std::size_t> &dims : {std::vector<std::size_t>{}, {1}, {6}, {1, 3, 4}, {2, 2, 2, 2}, {2, 3, 2, 1, 4}})
    {
        std::size_t n = 1;
        for (const auto dimension : dims)
        {
            n *= dimension;
        }
        for (int trial = 0; trial < 25; ++trial)
        {
            std::vector<std::uint32_t> a(n), b(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                a[i] = static_cast<std::uint32_t>(random());
                b[i] = static_cast<std::uint32_t>(random());
            }
            assert(multivariate_convolution(dims, a, b) == reference(dims, a, b));
        }
    }
    const std::vector<std::size_t> cube(10, 2);
    const std::vector<std::uint32_t> all(std::size_t{1} << cube.size(), kMod - 1);
    const auto answer = multivariate_convolution(cube, all, all);
    for (std::size_t i = 0; i < answer.size(); ++i)
    {
        assert(answer[i] == (std::uint32_t{1} << std::popcount(i)));
    }

    // 桁を広げる経路、二項変換、一部の軸だけを変換する経路を
    // 大きさの近い小さな入力で独立な二重ループと照合する。
    for (const auto &dims : std::vector<std::vector<std::size_t>>{
             {3, 5, 7}, {3, 3, 3, 3}, {2, 3, 5, 8}, {2, 2, 2, 23}, {15, 4, 2, 2},
             {1, 3, 1, 37, 2, 1, 2}, {41, 2, 2, 2}, {2, 2, 9, 20}, {3, 3, 3, 23}})
    {
        std::size_t n = 1;
        for (const auto width : dims)
        {
            n *= width;
        }
        std::vector<std::uint32_t> a(n), b(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            a[i] = static_cast<std::uint32_t>(random());
            b[i] = static_cast<std::uint32_t>(random());
        }
        assert(multivariate_convolution(dims, a, b) == reference(dims, a, b));
    }

    // 検査用に全係数を -1 とする。指数 s の項は各軸で s_i+1 通りに分けられる。
    // 総次数が18を超える内積、17積を超える行の積和、色付きNTTを含む。
    for (const auto &dims : std::vector<std::vector<std::size_t>>{
             {2, 2, 2, 2, 2, 2, 2, 2, 19}, {6, 6, 5, 5, 3, 3, 3}, {4, 5, 24, 2}, {4, 5, 24, 3},
             {2, 2, 2, 2, 16, 17}, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3}, {9, 9, 9, 9, 9}})
    {
        std::size_t n = 1;
        for (const auto width : dims)
        {
            n *= width;
        }
        const std::vector<std::uint32_t> input(n, kMod - 1);
        const auto product = multivariate_convolution(dims, input, input);
        assert(product.size() == n);
        for (std::size_t i = 0; i < n; ++i)
        {
            auto index = i;
            std::size_t expected = 1;
            for (const auto width : dims)
            {
                expected *= index % width + 1;
                index /= width;
            }
            assert(product[i] == expected);
        }
    }
    const std::vector<std::size_t> singletons(1024, 1);
    const std::vector<std::uint32_t> one{1};
    assert(multivariate_convolution(singletons, one, one) == one);
    expect_error<std::invalid_argument>([]
                                        {
                                            multivariate_convolution(std::array<std::size_t, 1>{0}, {}, {});
                                        });
    expect_error<std::length_error>([]
                                    {
                                        multivariate_convolution(std::array<std::size_t, 2>{std::size_t{1} << 18, 2}, {}, {});
                                    });
#ifndef SKIP_RUNTIME_CHECKS
    expect_error<std::invalid_argument>([]
                                        {
                                            multivariate_convolution({}, {}, {});
                                        });
    expect_error<std::invalid_argument>([]
                                        {
                                            multivariate_convolution({}, std::array<std::uint32_t, 1>{1}, {});
                                        });
#endif
}
