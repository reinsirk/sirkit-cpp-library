// SPDX-License-Identifier: CC0-1.0
#include "Math/Convolution_Recurrence.cpp"
#include <cassert>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace
{
using Edge = sirkit::ConvolutionTransition;
using Word = std::uint32_t;
using Row = std::vector<Word>;
using Matrix = std::vector<Row>;
using sirkit::convolution_recurrence;
constexpr Word mod = 998244353;

// すでに確定した項を、遷移と遅延ごとに未来の全項へ配る。
Matrix naive(Matrix data, const Matrix &w, const std::vector<Edge> &edges)
{
    for (auto &row : data)
    {
        for (auto &a : row)
        {
            a %= mod;
        }
    }
    for (std::size_t t = 0; t < data.front().size(); ++t)
    {
        for (auto e : edges)
        {
            for (std::size_t j = 0; j < w[e.kernel].size() && t + j + 1 < data.front().size(); ++j)
            {
                auto &a = data[e.to][t + j + 1];
                a = static_cast<Word>((a + std::uint64_t(data[e.from][t]) * w[e.kernel][j]) % mod);
            }
        }
    }
    return data;
}
void random_test()
{
    std::mt19937 rng(213);
    auto random = [&](std::size_t n)
    {
        Row r(n);
        for (auto &x : r)
        {
            x = static_cast<Word>(rng());
        }
        return r;
    };
    for (int i = 0; i < 380; ++i)
    {
        const std::size_t n = 1 + rng() % 4, t = rng() % 155, k = 1 + rng() % 5;
        Matrix a(n), w(k);
        for (auto &r : a)
        {
            r = random(t);
        }
        for (auto &r : w)
        {
            r = random(rng() % (t + 17));
        }
        std::vector<Edge> e;
        for (std::size_t j = 0, m = rng() % 8; j < m; ++j)
        {
            e.push_back({rng() % n, rng() % n, rng() % k});
        }
        assert(convolution_recurrence(a, w, e) == naive(a, w, e));
    }
    const std::vector<Edge> edges{{0, 0, 0}, {0, 1, 1}, {0, 1, 1}, {1, 0, 2}, {0, 0, 3}, {1, 1, 4}, {1, 1, 1}};
    for (std::size_t n : {32, 33, 64, 127, 128, 129, 160, 191, 192, 193, 224, 225, 255, 256, 257, 513, 641, 1023, 1024, 1025, 1187})
    {
        Matrix a{random(n), random(n)};
        Matrix w{random(n + 10), random(n - 1), random(64), {}, Row(n, mod)};
        assert(convolution_recurrence(a, w, edges) == naive(a, w, edges));
    }
}
template <class Error, class Call>
void raises(Call f)
{
    bool caught = false;
    try
    {
        f();
    }
    catch (const Error &)
    {
        caught = true;
    }
    assert(caught);
}
void examples()
{
    constexpr Word U = std::numeric_limits<Word>::max();
    assert(convolution_recurrence({}, {}, {}).empty());
    assert(convolution_recurrence({{}, {}}, {{1}}, {{0, 1, 0}}) == Matrix(2));
    assert(convolution_recurrence({{U}}, {{1}}, {{0, 0, 0}}) == Matrix{{U % mod}});
    assert((convolution_recurrence({{mod, U, 0}}, {}, {}) == Matrix{{0, U % mod, 0}}));
    assert((convolution_recurrence({{1, 0, 0, 0, 0, 0}}, {{1, 1}}, {{0, 0, 0}}) == Matrix{{1, 1, 2, 3, 5, 8}}));
    for (std::size_t n : {129, 2049, 40001})
    {
        Matrix a{Row(n)};
        a[0][0] = 1;
        auto x = convolution_recurrence(a, {Row(n, 1)}, {{0, 0, 0}});
        assert(x[0][0] == 1);
        Word sum = 1;
        for (std::size_t t = 1; t < n; ++t)
        {
            assert(x[0][t] == sum);
            sum = sum * 2 % mod;
        }
    }
    Matrix base{Row(1026, 1)};
    assert(convolution_recurrence(base, {Row(1026, mod)}, {{0, 0, 0}}) == base);
    // 遷移から参照しない長い列があっても、共有する短い列だけで答えが決まる。
    Matrix mixed{Row(1026, U), {1, 2}, Row(1026, mod)};
    std::vector<Edge> edges{{0, 0, 1}, {0, 0, 2}, {0, 0, 1}, {0, 0, 2}};
    assert(convolution_recurrence(base, mixed, edges) == naive(base, mixed, edges));
    for (std::size_t lag : {1, 16, 17, 255, 256, 257, 511, 512, 513, 1025})
    {
        Matrix kernels{Row(lag, 0)};
        kernels[0].back() = U;
        assert(convolution_recurrence(base, kernels, {{0, 0, 0}}) == naive(base, kernels, {{0, 0, 0}}));
    }
    raises<std::length_error>([]
                              {
                                  Matrix a(1);
                                  a[0].resize(sirkit::NTT<>::max_length() + 1);
                                  (void)convolution_recurrence(std::move(a), {}, {});
                              });
#ifndef SKIP_RUNTIME_CHECKS
    raises<std::invalid_argument>([]
                                  {
                                      (void)convolution_recurrence({{1}, {}}, {}, {});
                                  });
    for (auto e : std::vector<Edge>{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}})
    {
        raises<std::out_of_range>([e]
                                  {
                                      (void)convolution_recurrence({{}}, {{}}, {e});
                                  });
    }
#endif
}
} // namespace
int main(int argc, char **argv)
{
    if (argc > 1 && std::string_view(argv[1]) == "invalid")
    {
        (void)convolution_recurrence({{0, 1}, {0}}, {{}}, {{1, 0, 0}});
        return 0;
    }
    examples();
    random_test();
}
