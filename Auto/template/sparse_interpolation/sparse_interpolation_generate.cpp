// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。brute と次数・項数の上限を設定し、多項式の評価関数を生成する。
// 生成した sparse_interpolation.hpp は sparse_interpolation_solution.cpp で使う。このファイルの全文は生成ヘッダーにコメントとして残る。
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/render_header.hpp>
#include <sirkit/synthesis/sparse_interpolation.hpp>

#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#endif

using namespace std;

using Field = sirkit::ModInt998244353;

// max_degree は最大の指数以上、max_terms は係数が 0 でない項の数以上にする。
// この例では定数項、1次の項、1000次の項の計3項がある。
constexpr std::uint32_t max_degree = 1000;
constexpr std::size_t max_terms = 3;

// 復元したい多項式の値を返す。x の演算には上で選んだ Field の法を使う。
Field brute(Field x)
{
    return 3 - 2 * x + 7 * x.pow(1000);
}

// 出力の書式は sparse_interpolation.hpp.in で変更する。以下で各欄に入れる値を作る。
int main(int argc, char **argv)
{
    const auto fit = sirkit::synthesis::interpolate_sparse<Field>(
        max_degree, max_terms, brute, {.verification_queries = 8});
    if (!fit)
    {
        std::cerr << "No matching sparse polynomial. Check the bounds and samples.\n";
        return 1;
    }
    std::cerr << fit->terms.size() << " terms, " << fit->oracle_calls << " queries\n";

    std::ostringstream terms;
    for (const auto &term : fit->terms)
    {
        if (!terms.view().empty())
            terms << '\n';
        terms << "    answer = (answer + " << term.coefficient.val()
              << " * power(" << term.exponents.front() << ")) % mod;";
    }

    sirkit::synthesis::render_header(argc, argv, {{"MOD", std::to_string(Field::mod())},
                                                 {"TERMS", terms.str()}});
}
