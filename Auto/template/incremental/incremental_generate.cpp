// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。brute と窓の例を設定し、更新と集計を行う Window を生成する。
// 生成した incremental.hpp は incremental_solution.cpp で使う。このファイルの全文は生成ヘッダーにコメントとして残る。
#include <sirkit/synthesis/field.hpp>
#include <sirkit/synthesis/incremental.hpp>
#include <sirkit/synthesis/render_header.hpp>

#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <array>
#include <iostream>
#include <span>
#include <sstream>
#include <string>
#include <vector>
#endif

using namespace std;

namespace synth = sirkit::synthesis;
using Field = sirkit::ModInt998244353;

// 現在の窓全体から求めたい値を返す。例えば二乗和なら sum += x * x に変更する。
Field brute(std::span<const Field> values)
{
    Field sum = 0;
    for (auto x : values)
        sum += x;
    return sum;
}

int main(int argc, char **argv)
{
    // samples には長さや値が異なる窓を入れる。空の窓で値が定義できない場合は {} を外す。
    // 例えば平均を求めるときは、長さの異なる窓を増やし、和と平均を区別できるようにする。
    const std::vector<std::vector<Field>> samples{{}, {1}, {8}, {-5, 1}, {2, 3, 4}};
    // validation には推定した式を照合するため、samples に含まれない窓を入れる。
    const std::vector<std::vector<Field>> validation{{2, 4, 6}, {-3}, {4, 0, -2, 1}};
    const auto result = synth::synthesize_incremental<Field>(samples, validation, brute);
    if (!result)
    {
        std::cerr << "No matching incremental model.\n";
        return 1;
    }

    const auto &model = result->model;

    // 推定式の各項を incremental.hpp.in の Window が持つ変数で表す。
    constexpr std::array factors{"Field(queue_.size())", "sum_", "squares_"};
    std::ostringstream numerator;
    for (const auto &term : model.terms())
    {
        numerator << " + Field(" << term.coefficient.val() << ")";
        for (std::size_t i = 0; i < factors.size(); ++i)
            for (unsigned j = 0; j < term.powers[i]; ++j)
                numerator << " * " << factors[i];
    }
    const auto empty = model.evaluate({});
    synth::render_header(argc, argv, {{"MOD", std::to_string(Field::mod())},
                                      {"EMPTY", empty ? "Field(" + std::to_string(empty->val()) + ")" : "std::nullopt"},
                                      {"NUMERATOR", numerator.str()},
                                      {"POWER", std::to_string(model.denominator_power())}});
}
