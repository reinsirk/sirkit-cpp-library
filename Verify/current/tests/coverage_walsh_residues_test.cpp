// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Walsh_Hadamard.cpp"
#include <atcoder/modint>
#include <cassert>
#include <cstddef>
#include <random>
#include <vector>

namespace
{
template <class Mint>
void compare_transform(std::size_t n)
{
    std::mt19937 rng(1217);
    std::vector<Mint> input(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        // 大きな正負の和、0、乱数を隣接する行に置く。
        switch (i / 4096 % 4)
        {
        case 0: input[i] = Mint::mod() - 1; break;
        case 1: input[i] = i % 2 ? Mint::mod() - 1 : 0; break;
        case 2: input[i] = 0; break;
        default: input[i] = rng(); break;
        }
    }
    auto expected = input;
    for (std::size_t h = 1; h < n; h *= 2)
    {
        for (std::size_t i = 0; i < n; i += 2 * h)
        {
            for (std::size_t j = i; j < i + h; ++j)
            {
                const auto a = expected[j], b = expected[j + h];
                expected[j] = a + b;
                expected[j + h] = a - b;
            }
        }
    }
    auto actual = input;
    sirkit::walsh_hadamard_transform(actual);
    assert(actual == expected);
    sirkit::inverse_walsh_hadamard_transform(actual);
    assert(actual == input);
}
} // namespace

int main()
{
    for (int k : {11, 12, 13, 15, 16, 17, 20, 21})
    {
        compare_transform<atcoder::modint998244353>(std::size_t{1} << k);
    }
    compare_transform<atcoder::static_modint<9>>(65536);
    compare_transform<atcoder::static_modint<65537>>(65536);
    compare_transform<atcoder::static_modint<2147483647>>(65536);
    atcoder::modint::set_mod(998244353);
    compare_transform<atcoder::modint>(65536);
}
