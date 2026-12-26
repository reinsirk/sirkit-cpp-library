// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。brute と次数・項数の上限を設定し、多項式の評価関数を生成する。
// 生成した sparse_interpolation.hpp は sparse_interpolation_solution.cpp で使う。このファイルは提出しない。
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/sparse_interpolation.hpp>

#include <cstddef>
#include <cstdint>
#include <iostream>

using Field = sirkit::ModInt998244353;

// 1変数の多項式を評価する関数と、次数・非零項数の上限を変更する。
constexpr std::uint32_t max_degree = 1000;
constexpr std::size_t max_terms = 3;

Field brute(Field x)
{
    return 3 - 2 * x + 7 * x.pow(1000);
}

int main()
{
    const auto fit = sirkit::synthesis::interpolate_sparse<Field>(
        max_degree, max_terms, brute, {.verification_queries = 8});
    if (!fit)
    {
        std::cerr << "No matching sparse polynomial. Check the bounds and samples.\n";
        return 1;
    }
    std::cerr << fit->terms.size() << " terms, " << fit->oracle_calls << " queries\n";

    std::cout << R"cpp(// SPDX-License-Identifier: CC0-1.0
#pragma once
#include <cstdint>

namespace sirkit_synthesized
{
inline std::uint64_t sparse_evaluate(std::int64_t x)
{
    constexpr std::int64_t mod = )cpp" << Field::mod() << R"cpp(;
    const auto base = static_cast<std::uint64_t>((x % mod + mod) % mod);
    const auto power = [base](std::uint32_t n) {
        std::uint64_t result = 1, a = base;
        while (n != 0)
        {
            if (n & 1) result = result * a % mod;
            a = a * a % mod;
            n >>= 1;
        }
        return result;
    };
    std::uint64_t answer = 0;
)cpp";
    for (const auto &term : fit->terms)
        std::cout << "    answer = (answer + " << term.coefficient.val()
                  << " * power(" << term.exponents.front() << ")) % mod;\n";
    std::cout << "    return answer;\n}\n} // namespace sirkit_synthesized\n";
}
