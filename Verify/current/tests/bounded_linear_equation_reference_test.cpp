// SPDX-License-Identifier: CC0-1.0
#include "Math/Bounded_Linear_Equation.cpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <random>
#include <string_view>

namespace
{
using Term = sirkit::BoundedLinearVariable;
using U = std::uint64_t;
using sirkit::count_bounded_linear_solutions;
constexpr auto M = std::numeric_limits<std::uint32_t>::max();
constexpr auto T = std::numeric_limits<U>::max();

U brute(Term a, Term b, Term c, U t)
{
    U total = 0;
    for (U x = 0; x < a.count; ++x)
    {
        for (U y = 0; y < b.count; ++y)
        {
            for (U z = 0; z < c.count; ++z)
            {
                total += (a.coefficient * x + b.coefficient * y + c.coefficient * z == t);
            }
        }
    }
    return total;
}

void compare(Term a, Term b, Term c, U t)
{
    const auto count = brute(a, b, c, t);
    assert(count_bounded_linear_solutions(a, b, c, t) == count);
    assert(count_bounded_linear_solutions(c, a, b, t) == count);
    assert(count_bounded_linear_solutions(b, c, a, t) == count);
}

void exhaustive()
{
    std::array<Term, 20> inputs{};
    for (unsigned i = 0; i < inputs.size(); ++i)
    {
        inputs[i] = {i % 5, i / 5};
    }
    for (auto a : inputs)
    {
        for (auto b : inputs)
        {
            for (U t = 0; t <= 26; ++t)
            {
                assert(count_bounded_linear_solutions(a, b, t) == brute(a, b, {1, 1}, t));
                for (auto c : inputs)
                {
                    compare(a, b, c, t);
                }
            }
        }
    }
}

void large()
{
    constexpr Term one{1, M}, free{0, M}, max{M, M};
    assert(count_bounded_linear_solutions(free, free, 0) == U(M) * M);
    assert(count_bounded_linear_solutions(free, free, one, 0) == U(M) * M);
    assert(count_bounded_linear_solutions(free, free, free, 1) == 0);
    assert(count_bounded_linear_solutions(free, free, {0, 0}, 0) == 0);
    assert(count_bounded_linear_solutions({0, 3}, {0, 3}, {0, 5}, 0) == 45);
    // (2^32-1) * 641 * 6700417 = 2^64-1。次の値は範囲外。
    assert(count_bounded_linear_solutions(free, {0, 641}, {0, 6700417}, 0) == T);
    bool threw = false;
    try
    {
        (void)count_bounded_linear_solutions({0, 1U << 31}, {0, 1U << 31}, {0, 4}, 0);
    }
    catch (const std::overflow_error &)
    {
        threw = true;
    }
    assert(threw);
    // 3 変数の和を固定。上限に初めて当たる直前と直後、反転対称な位置。
    const U triangle = U(M) * (U(M) + 1) / 2;
    assert(count_bounded_linear_solutions(one, one, one, M - 1) == triangle);
    assert(count_bounded_linear_solutions(one, one, one, M) == triangle + M - 2);
    assert(count_bounded_linear_solutions(one, one, one, 2 * U(M) - 2) == triangle);
    assert(count_bounded_linear_solutions(one, one, one, T) == 0);
    assert(count_bounded_linear_solutions(max, {M - 1, M}, max, T) == M - 3);
    assert(count_bounded_linear_solutions(max, max, max, T) == triangle + 3 * U(M) - 12);
    assert(count_bounded_linear_solutions(max, max, max, T - 1) == 0);
    assert(count_bounded_linear_solutions(max, one, T) == 0);
    const U offset = U(M) * (M - 2);
    // 係数が連続する 2 値なので、合計が M の倍数なら第 2 変数は必ず 0。
    assert(count_bounded_linear_solutions(max, {M - 1, M}, max, offset) == M - 1);
    assert(count_bounded_linear_solutions({1, 2}, {2, 3}, {3, 7}, T) == 0);
}

void random_inputs()
{
    std::mt19937 rng(315);
    for (int j = 0; j < 20000; ++j)
    {
        auto make = [&]() -> Term
        {
            return {static_cast<std::uint32_t>(j % 2 ? rng() : rng() % 256), 1 + static_cast<std::uint32_t>(rng() % 17)};
        };
        const auto a = make(), b = make(), c = make();
        U t = U(a.coefficient) * (rng() % a.count) + U(b.coefficient) * (rng() % b.count) + U(c.coefficient) * (rng() % c.count);
        compare(a, b, c, t);
        compare(a, b, c, t + 1);
    }
}
} // namespace

int main(int argc, char **argv)
{
    if (argc > 1 && std::string_view(argv[1]) == "invalid")
    {
        const Term a{0, M};
        (void)count_bounded_linear_solutions(a, a, a, 0);
        return 0;
    }
    large();
    exhaustive();
    random_inputs();
}
