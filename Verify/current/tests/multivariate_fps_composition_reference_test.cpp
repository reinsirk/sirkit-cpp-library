// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Multivariate_FPS_Composition.cpp"
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

namespace
{
using sirkit::multivariate_fps_compose;
using Word = std::uint32_t;
using Wide = std::uint64_t;
using Poly = std::vector<Word>;
using Shape = std::vector<std::size_t>;
constexpr Word kMod = 998244353;
constexpr Word kMax = std::numeric_limits<Word>::max();
constexpr std::size_t kLimit = std::size_t{1} << 18;

// For coefficient i, a monomial j can divide i exactly when no digit borrows.
bool Divides(const Shape &shape, std::size_t i, std::size_t j)
{
    for (const auto width : shape)
    {
        if (i % width < j % width)
        {
            return false;
        }
        i /= width;
        j /= width;
    }
    return true;
}

void CheckSmall(const Shape &shape, const Poly &f, const Poly &g)
{
    Poly h(g.size());
    for (auto it = f.rbegin(); it != f.rend(); ++it)
    {
        Poly next(g.size());
        next[0] = *it % kMod;
        for (std::size_t i = 0; i < g.size(); ++i)
        {
            for (std::size_t j = 0; j <= i; ++j)
            {
                if (Divides(shape, i, j))
                {
                    next[i] = Word((next[i] + Wide(g[j]) * h[i - j]) % kMod);
                }
            }
        }
        h.swap(next);
    }
    assert(multivariate_fps_compose(shape, f, g) == h);
}

void CheckRandom()
{
    std::mt19937 rng(241224);
    for (const Shape &shape : {Shape{},
                               {1},
                               {1, 7, 1},
                               {2, 3},
                               {3, 2},
                               {3, 1, 5, 2},
                               {2, 2, 2, 2, 2},
                               {7, 3, 2},
                               {2, 31},
                               {32, 2},
                               {65}})
    {
        std::size_t n = 1, degree = 0;
        for (auto width : shape)
        {
            n *= width;
            degree += width - 1;
        }
        for (auto m : {std::size_t{0}, std::size_t{1}, degree, degree + 1, degree + 2, n + 3})
        {
            Poly f(m), g(n);
            for (auto &x : f)
            {
                x = Word(rng());
            }
            for (auto &x : g)
            {
                x = Word(rng());
            }
            for (auto c : {0U, kMod, kMax})
            {
                g[0] = c;
                CheckSmall(shape, f, g);
            }
        }
    }
}

// F(t) = (1+t)^r, G = -1 + d * product_i (1-a_i x_i)^(-1).
// F(G)[j] = d^r * product_i binom(r+j_i-1,j_i) * a_i^j_i.
void CheckDense(const Shape &shape, Word d)
{
    constexpr Word r = 65535;
    Poly inv(r + 1), f(r + 1);
    inv[1] = f[0] = 1;
    Word constant = 1;
    for (Word i = 1; i <= r; ++i)
    {
        if (i > 1)
        {
            inv[i] = Word(kMod - Wide(kMod / i) * inv[kMod % i] % kMod);
        }
        f[i] = Word(Wide(f[i - 1]) * (r - i + 1) % kMod * inv[i] % kMod);
        constant = Word(Wide(constant) * d % kMod);
    }
    Poly g{d}, answer{constant};
    Word a = 2;
    for (const auto width : shape)
    {
        const auto stride = g.size();
        for (std::size_t j = 1; j < width; ++j)
        {
            const Wide ratio = Wide(a) * (r + j - 1) % kMod * inv[j] % kMod;
            for (std::size_t i = (j - 1) * stride; i < j * stride; ++i)
            {
                g.push_back(Word(Wide(g[i]) * a % kMod));
                answer.push_back(Word(answer[i] * ratio % kMod));
            }
        }
        ++a;
    }
    --g[0];
    assert(multivariate_fps_compose(shape, f, g) == answer);
}

// The lower degrees of one color must survive until every other color is read.
// Preserve the original minimal example. Also add a second monomial, a
// constant and a higher power so the full restoration path is exercised.
void CheckRestoration(std::size_t width)
{
    Poly g(width * width);
    g[width + 1] = 1;
    Poly f(width + 1);
    f[2] = f.back() = 1;
    CheckSmall({width, width}, f, g);
    g[0] = g[width + 2] = 1;
    f.resize(51);
    f[50] = 1;
    CheckSmall({width, width}, f, g);
}

void CheckShortPolynomials()
{
    std::mt19937 rng(20261224);
    Poly g(257);
    for (auto &value : g)
    {
        value = Word(rng());
    }
    for (std::size_t m : {3, 9, 16, 17, 68, 256})
    {
        Poly f(m);
        for (auto &value : f)
        {
            value = Word(rng());
        }
        CheckSmall({257}, f, g);
    }
}

template <class Error>
void ExpectError(const Shape &shape, const Poly &f, const Poly &g)
{
    try
    {
        (void)multivariate_fps_compose(shape, f, g);
        assert(false);
    }
    catch (const Error &)
    {
    }
}
}

int main()
{
    CheckSmall(Shape(1024, 1), {kMax, 1, kMod, kMax}, {kMax});
    CheckSmall({2, 3}, {0, 0, 1}, {0, 1, 1, 0, 0, 0}); // x^2 vanishes, never becomes y.
    CheckSmall({3, 2}, {0, 0, 1}, {0, 1, 0, 1, 0, 0});
    CheckSmall({2, 3}, {kMax, kMax}, Poly(6, kMod));
    CheckSmall({2, 3}, Poly(7, kMod), Poly(6, kMax));
    CheckSmall({2}, {1, kMod - 2, 1}, {1, 1}); // (1-t)^2 vanishes at t=1+x mod x^2.
    CheckSmall({2, 2}, {3, 4, 5}, {7, kMod, 0, 0});
    CheckSmall({2, 2, 3}, {1, 7, 11}, Poly(12, 4));
    CheckSmall({3, 4}, {1, 2, 3, 4, 5}, {0, 7, 0, 6, 0, 0, 0, 0, 0, 0, 0, 0});
    CheckSmall({2, 3}, {1, 2, 3, 4}, {7, 0, 1, 0, 0, 0}); // G is independent of x.
    // y^2(1+z) の二乗は y^3=0 で消える。逆変換中に高い次数を捨てると残ってしまう。
    Poly high(81);
    high[6] = high[15] = 1;
    CheckSmall({3, 3, 3, 3}, {0, 0, 1}, high);
    CheckRandom();
    CheckRestoration(7);
    CheckRestoration(17);
    CheckRestoration(32);
    CheckSmall({18}, Poly(7, 2), Poly(18, 3));
    CheckSmall({29}, Poly(13, 7), Poly(29, 13));
    CheckSmall({19, 17}, Poly(13, 5), Poly(323, 12));
    CheckSmall({17, 17}, Poly(12, kMax), Poly(289, kMax));
    CheckSmall({2, 17, 17}, Poly(10, 1), Poly(578, 1));
    CheckSmall({2, 3}, {kMod - 3, 12, kMod - 18, 12, kMod - 3}, Poly(6, 1));
    // Every nonconstant term has degree > D/2 or, in the second case, exactly D/2.
    CheckSmall({2, 3}, {kMax, kMax, kMax}, {0, 0, 0, 1, 1, 1});
    CheckSmall({3, 3}, {1, 0, 1}, {1, 0, 1, 0, 2, 0, 0, 0, 1});
    CheckSmall({3, 3}, {1, 2, 3}, {1, 0, 0, 0, 0, 1, 0, 1, 0});
    CheckSmall({5, 1, 3}, {kMax, 2, kMax, kMax}, {0, 0, 0, 0, 0, 0, kMax, 0, 0, 0, 0, 0, 0, 0, 0});
    // Horner 法の直接計算と SIMD を切り替える境界。
    for (std::size_t t : {127, 128, 129})
    {
        for (std::size_t n : {7, 8, 9, 16, 17, 24, 25, 31, 32, 33})
        {
            CheckSmall({n}, Poly(t, kMax), Poly(n, kMax));
        }
    }
    // 高い次数で始まるため、幅32でも必要な Y の幅は 4。
    for (std::size_t n : {32, 33})
    {
        Poly inner(n);
        inner[12] = 1;
        inner[13] = kMax;
        CheckSmall({n}, Poly(n, 2), inner);
    }
    CheckShortPolynomials();
    Poly shifted(134);
    shifted[34] = shifted[67] = 1;
    CheckSmall({67, 2}, Poly(64, 2), shifted);
    CheckDense({4, 4, 4, 4, 1, 4, 4, 4}, 1);
    CheckDense({2, 2, 5, 5, 5, 3}, 2);
    CheckDense({3, 3, 3, 3, 3, 3, 3, 3, 3, 3}, 1);
    // 5,4 の順に処理すると長さ 5×4 の列を 8 個ずつ処理する。
    CheckSmall({3, 4, 5, 3}, Poly(10, kMax), Poly(180, kMax));
    CheckSmall({3, 4, 5, 3}, Poly(3, kMax), Poly(180, kMax));
    CheckDense({17, 17, 17}, 2);
    CheckDense({33, 32}, 2);
    CheckDense({19, 17}, 1);
    CheckDense({65, 64, 63}, 2);
    CheckDense({513, 510}, 2);
    CheckDense({256, 256}, 1);
    CheckDense({1024}, 2);
    CheckDense(Shape(16, 2), 2);
    CheckDense({3, 17, 5, 1, 257}, 1);

    Poly f(kLimit);
    f.back() = 1;
    assert(multivariate_fps_compose(Shape{2}, f, Poly{1, 1}) == Poly({1, kLimit - 1}));
    assert(multivariate_fps_compose(Shape(18, 2), Poly{0, 1}, Poly(kLimit, kMax)) ==
           Poly(kLimit, kMax % kMod));
    ExpectError<std::invalid_argument>({2, 0, 3}, {}, {});
    ExpectError<std::invalid_argument>({}, {}, {});
    ExpectError<std::invalid_argument>({2, 2}, {1}, Poly(3));
    ExpectError<std::invalid_argument>({1}, {0}, Poly(2));
    ExpectError<std::length_error>({kLimit, 2}, {}, {});
    ExpectError<std::length_error>({2, std::numeric_limits<std::size_t>::max()}, {0}, {});
    ExpectError<std::length_error>({}, Poly(kLimit + 1), {0});
}
