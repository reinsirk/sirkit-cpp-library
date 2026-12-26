// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。samples と探索範囲を設定し、第 n 項を求める関数を生成する。
// 生成した recurrence.hpp は recurrence_solution.cpp で使う。このファイルの全文は生成ヘッダーにコメントとして残る。
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/recurrence.hpp>
#include <sirkit/synthesis/render_header.hpp>

#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <cstddef>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#endif

using namespace std;

using Field = sirkit::ModInt998244353;

// 何項前まで参照するかを max_order に、係数を表す多項式の次数の上限を max_degree に指定する。
// 例えばフィボナッチ数列は2項前までを使い、係数は定数なので 2 と 0 を指定する。
// 末尾の holdout 項は推定には使わず、候補との照合に使う。
constexpr std::size_t max_order = 2, max_degree = 0, holdout = 5;

// ここを愚直解に置き換え、第0項から順に返す。候補が見つからないときは項数も増やす。
std::vector<Field> samples()
{
    std::vector<Field> terms{0, 1};
    for (std::size_t i = 2; i < 16; ++i)
        terms.push_back(terms[i - 1] + terms[i - 2]);
    return terms;
}

int main(int argc, char **argv)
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

    // ここから先は recurrence.hpp.in に渡す係数と初期値を並べる。
    std::ostringstream coefficients, initial;
    for (const auto &row : model.coefficients())
    {
        coefficients << "        {";
        for (const Field x : row)
            coefficients << x.val() << ',';
        coefficients << "},\n";
    }
    for (std::size_t i = 0; i < model.order(); ++i)
        initial << terms[i].val() << ',';

    sirkit::synthesis::render_header(argc, argv, {{"MOD", std::to_string(Field::mod())},
                                                 {"ORDER", std::to_string(model.order())},
                                                 {"DEGREE", std::to_string(model.degree())},
                                                 {"COEFFICIENTS", coefficients.str()},
                                                 {"INITIAL", initial.str()}});
}
