// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Multivariate_FPS_Composition.cpp"
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace
{
// G=sum_i (X_i+X_i^2) と置くと、F=1+T+...+T^D は D=sum_i(d_i-1) で (1-G)F(G)=1 を満たす。
void CheckGeometric(const std::vector<std::size_t> &dims)
{
    using Word = std::uint32_t;
    constexpr Word kMod = 998244353;
    std::size_t n = 1, terms = 1;
    for (auto d : dims)
    {
        n *= d;
        terms += d - 1;
    }
    std::vector<Word> g(n);
    std::size_t stride = 1;
    for (auto d : dims)
    {
        g[stride] = 1;
        if (d > 2)
        {
            g[2 * stride] = 1;
        }
        stride *= d;
    }
    const std::vector<Word> f(terms, 1);
    const auto h = sirkit::multivariate_fps_compose(dims, f, g);
    assert(h.size() == n && h[0] == 1);
    for (std::size_t i = 1; i < n; ++i)
    {
        std::uint64_t sum = 0;
        stride = 1;
        for (auto d : dims)
        {
            if (i / stride % d != 0)
            {
                sum += h[i - stride];
                if (i / stride % d >= 2)
                {
                    sum += h[i - 2 * stride];
                }
            }
            stride *= d;
        }
        assert(h[i] == sum % kMod);
    }
}

// (1+X+Y)^128 の隣り合う係数を比較する。定数項が非零で外側が長い場合。
void CheckShift(std::size_t w)
{
    constexpr std::uint32_t kMod = 998244353;
    const std::size_t n = 7 * w;
    std::vector<std::uint32_t> f(129), g(n);
    f.back() = 1;
    g[0] = g[1] = g[w] = 1;
    const std::vector<std::size_t> shape{w, 7};
    const auto h = sirkit::multivariate_fps_compose(shape, f, g);
    assert(h.size() == n && h[0] == 1);
    for (std::size_t i = 1; i < n; ++i)
    {
        const auto stride = i % w ? 1 : w;
        const auto mult = i % w ? i % w : i / w;
        const auto remaining = 129 - i % w - i / w;
        assert(std::uint64_t{h[i]} * mult % kMod == std::uint64_t{h[i - stride]} * remaining % kMod);
    }
}
} // namespace
int main()
{
    // AVX2 の有無で積和の処理が変わる。幅が 8 の倍数にならない場合も含める。
    for (std::size_t w : {4, 10, 11, 18, 19, 26, 27})
    {
        CheckShift(w);
    }
    CheckGeometric({33, 19});
    CheckGeometric({19, 19, 19});
    CheckGeometric({5, 5, 5, 5, 5});
    CheckGeometric({2, 3, 5, 3, 3});
}
