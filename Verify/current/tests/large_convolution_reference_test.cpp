// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Large_Convolution.cpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>

template <std::uint32_t Mod, std::uint32_t Root>
static void check(const std::vector<std::uint32_t> &a, const std::vector<std::uint32_t> &b, std::size_t length)
{
    const auto got = sirkit::convolution_mod_large<Mod, Root>(a, b, length);
    if (a.empty() || b.empty())
    {
        assert(got.empty());
        return;
    }
    std::vector<std::uint32_t> expected(a.size() + b.size() - 1);
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        for (std::size_t j = 0; j < b.size(); ++j)
        {
            const auto product = std::uint64_t{a[i] % Mod} * (b[j] % Mod);
            expected[i + j] = static_cast<std::uint32_t>((expected[i + j] + product) % Mod);
        }
    }
    assert(got == expected);
}

static void check_invalid_length(std::size_t length)
{
    const std::vector<std::uint32_t> a(30, 1);
    bool caught = false;
    try
    {
        (void)sirkit::convolution_mod_large<17, 3>(a, a, length);
    }
    catch (const std::invalid_argument &)
    {
        caught = true;
    }
    assert(caught);
}

int main()
{
    constexpr auto kMax = std::numeric_limits<std::uint32_t>::max();
    check<17, 3>({}, {1}, 16);
    check<17, 3>({1, 0, 7}, {}, 16);
    check<17, 3>({1, 0, kMax}, {15, 16, 9, 0}, 16);
    check<17, 3>({1, kMax, 0}, {15}, 16);
    check_invalid_length(0);
    check_invalid_length(1);
    check_invalid_length(3);
    check_invalid_length(32);

    std::mt19937 rng(180217);
    for (std::size_t n = 16; n <= 48; n += 2)
    {
        for (std::size_t m = 17; m <= 45; m += 4)
        {
            std::vector<std::uint32_t> a(n), b(m);
            std::generate(a.begin(), a.end(), [&]
                          {
                              return rng();
                          });
            std::generate(b.begin(), b.end(), [&]
                          {
                              return rng();
                          });
            // 片方だけ1区画、両方を分割、1回で変換する場合を比較する。
            check<998244353, 3>(a, b, 128);
            check<998244353, 3>(a, b, 64);
            check<17, 3>(a, b, 16);
            check<2013265921, 31>(a, b, 4);
        }
    }
    std::vector<std::uint32_t> sparse(105), dense(130);
    sparse[52] = 92411;
    std::iota(dense.begin(), dense.end(), 19);
    check<998244353, 3>(sparse, dense, 32);
    check<998244353, 3>(dense, sparse, 32);
    check<998244353, 3>(std::vector<std::uint32_t>(64), dense, 32);
    check<998244353, 3>(std::vector<std::uint32_t>(65, 2), dense, 128);
    check<2013265921, 31>(dense, std::vector<std::uint32_t>(67, kMax), 128);
    check<998244353, 3>(std::vector<std::uint32_t>(35, 39), std::vector<std::uint32_t>(53, 17), 128);
    std::vector<std::uint32_t> long_sparse(3311), short_dense(37);
    std::iota(short_dense.begin(), short_dense.end(), 5);
    long_sparse[531] = kMax;
    long_sparse.back() = 19;
    check<998244353, 3>(short_dense, long_sparse, 1024);
    check<998244353, 3>(long_sparse, short_dense, 1024);
    check<998244353, 3>(short_dense, dense, 1024);

    // Exercise both packed transform lengths and the block fallback.
    check<998244353, 3>(dense, dense, 256);
    check<998244353, 3>(dense, dense, 128);
    check<998244353, 3>(dense, dense, 64);
    std::vector<std::uint32_t> short_left(65, kMax), short_right(65, 2);
    short_left.back() = 7;
    short_right.front() = 8;
    check<998244353, 3>(short_left, short_right, 128);
    check<2013265921, 31>(dense, dense, 256);
    check<2013265921, 31>(dense, dense, 128);
    std::vector<std::uint32_t> sparse_blocks(129);
    sparse_blocks[64] = 5;
    check<998244353, 3>(sparse_blocks, dense, 128);
    check<998244353, 3>(dense, sparse_blocks, 128);

    constexpr std::size_t long_length = 1 << 18;
    std::vector<std::uint32_t> first(long_length + 17, 1), second(long_length - 14, 1);
    // The perturbations keep the large mixed-radix path in use.
    first.front() = 2;
    second.back() = 3;
    const auto product = sirkit::convolution_mod_large(first, second, long_length);
    assert(product.size() == first.size() + second.size() - 1);
    for (std::size_t i = 0; i < product.size(); ++i)
    {
        auto expected = std::min({i + 1, first.size(), second.size(), product.size() - i});
        expected += i < second.size();
        expected += i + 1 >= second.size() ? 2 : 0;
        expected += i + 1 == second.size() ? 2 : 0;
        assert(product[i] == expected);
    }
}
