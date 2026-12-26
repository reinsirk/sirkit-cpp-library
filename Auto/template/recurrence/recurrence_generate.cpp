// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。samples と探索範囲を設定し、第 n 項を求める関数を生成する。
// 生成した recurrence.hpp は recurrence_solution.cpp で使う。このファイルは提出しない。
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/recurrence.hpp>

#include <cstddef>
#include <iostream>
#include <vector>

using Field = sirkit::ModInt998244353;

// 数列の先頭からの項と、漸化式の位数・係数の次数の上限を変更する。
// 末尾の holdout 項は推定には使わず、候補との照合に使う。
constexpr std::size_t max_order = 2, max_degree = 0, holdout = 5;

std::vector<Field> samples()
{
    std::vector<Field> terms{0, 1};
    for (std::size_t i = 2; i < 16; ++i)
        terms.push_back(terms[i - 1] + terms[i - 2]);
    return terms;
}

int main()
{
    const auto terms = samples();
    const auto fit = sirkit::synthesis::search_polynomial_recurrence<Field>(
        terms, max_order, max_degree, {.holdout_terms = holdout});
    if (!fit || fit->holdout_predictions == 0)
    {
        std::cerr << "No validated recurrence. Check the samples and search bounds.\n";
        return 1;
    }
    const auto &model = fit->recurrence;
    std::cerr << "order " << model.order() << ", degree " << model.degree() << '\n';
    std::cout << R"cpp(// SPDX-License-Identifier: CC0-1.0
#pragma once
#include <array>
#include <iterator>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace sirkit_synthesized
{
inline std::uint64_t recurrence_term(std::uint64_t n)
{
    using U = std::uint64_t;
    constexpr U mod = )cpp" << Field::mod() << ";\n"
              << "    constexpr std::size_t r = " << model.order() << ";\n"
              << "    constexpr U coefficients[r + 1][" << model.degree() + 1 << "] = {\n";
    for (const auto &row : model.coefficients())
    {
        std::cout << "        {";
        for (const Field x : row)
            std::cout << x.val() << ',';
        std::cout << "},\n";
    }
    std::cout << "    };\n    std::array<U, r> initial{";
    for (std::size_t i = 0; i < model.order(); ++i)
        std::cout << terms[i].val() << ',';
    std::cout << "};\n    if (n < r) return initial[n];\n";
    if (model.degree() == 0)
    {
        // 定数係数なら特性多項式で x^n を割った余りを二乗法で求める。
        std::cout << R"cpp(    using Poly = std::array<U, r>;
    const auto multiply = [&](const Poly &a, const Poly &b) {
        std::array<U, 2 * r - 1> c{};
        for (std::size_t i = 0; i < r; ++i)
            for (std::size_t j = 0; j < r; ++j)
                c[i + j] = (c[i + j] + a[i] * b[j]) % mod;
        for (std::size_t k = c.size(); k-- > r;)
            for (std::size_t j = 0; j < r; ++j)
                c[k - r + j] = (c[k - r + j] + c[k] * (mod - coefficients[j][0])) % mod;
        Poly result{};
        for (std::size_t j = 0; j < r; ++j) result[j] = c[j];
        return result;
    };
    Poly result{1}, base{};
    if constexpr (r == 1) base[0] = (mod - coefficients[0][0]) % mod;
    else base[1] = 1;
    while (n != 0)
    {
        if (n & 1) result = multiply(result, base);
        base = multiply(base, base);
        n >>= 1;
    }
    U answer = 0;
    for (std::size_t j = 0; j < r; ++j) answer = (answer + result[j] * initial[j]) % mod;
    return answer;
)cpp";
    }
    else
    {
        // 多項式係数の場合は直近 r 項から次の項を求める。
        std::cout << R"cpp(    for (U k = 0; ; ++k)
    {
        const auto coefficient = [&](std::size_t j) {
            U value = 0;
            for (auto it = std::rbegin(coefficients[j]); it != std::rend(coefficients[j]); ++it)
                value = (value * (k % mod) + *it) % mod;
            return value;
        };
        U denominator = coefficient(r);
        if (denominator == 0) throw std::domain_error("recurrence has a pole");
        U value = 0;
        for (std::size_t j = 0; j < r; ++j)
            value = (value + (mod - coefficient(j)) * initial[(k + j) % r]) % mod;
        if (denominator != 1)
            for (U e = mod - 2; e != 0; e >>= 1)
            {
                if (e & 1) value = value * denominator % mod;
                denominator = denominator * denominator % mod;
            }
        if (k == n - r) return value;
        initial[k % r] = value;
    }
)cpp";
    }
    std::cout << "}\n} // namespace sirkit_synthesized\n";
}
