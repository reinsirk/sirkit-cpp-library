// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。cost と仕事の例を設定し、並べ替えに使う比較関数を生成する。
// 生成した greedy.hpp は greedy_solution.cpp で使う。このファイルの全文は生成ヘッダーにコメントとして残る。
#include <sirkit/synthesis/greedy.hpp>
#include <sirkit/synthesis/render_header.hpp>

#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <string>
#include <vector>
#endif

using namespace std;

namespace synth = sirkit::synthesis;
// 仕事1件の属性数を指定する。属性の順番は cost、入力例、greedy_solution.cpp でそろえる。
constexpr std::size_t kFeatures = 2; // 所要時間、重み
using Job = synth::GreedyItem<kFeatures>;

// jobs を先頭から処理したときに最小化したい値を返す。提出用の費用計算も同じ式に変更する。
std::uint64_t cost(std::span<const Job> jobs)
{
    std::uint64_t time = 0, total = 0;
    for (auto [duration, weight] : jobs)
    {
        time += duration;
        total += time * weight;
    }
    return total;
}

int main(int argc, char **argv)
{
    // pairs には順序を入れ替えると費用が変わる仕事の組を入れる。
    const std::array pairs{std::array{Job{1, 1}, Job{2, 10}}, std::array{Job{2, 3}, Job{3, 4}},
                           std::array{Job{2, 2}, Job{3, 4}}};
    // validation では全順列を調べる。少数の仕事からなる別の例を用意する。
    const std::vector<std::vector<Job>> validation{{{9, 2}, {2, 3}, {5, 7}}, {{1, 0}, {4, 2}, {2, 1}}};
    const auto result = synth::synthesize_greedy_order<kFeatures>(pairs, validation, cost);
    if (!result)
    {
        std::cerr << "No matching greedy order.\n";
        return 1;
    }

    const auto order = result->order;
    const auto denominator = order.denominator();
    synth::render_header(argc, argv, {{"FEATURES", std::to_string(kFeatures)},
                                      {"NUMERATOR", std::to_string(order.numerator())},
                                      {"USE_RATIO", denominator ? "1" : "0"},
                                      {"DENOMINATOR", std::to_string(denominator.value_or(0))},
                                      {"DESCENDING", order.descending() ? "true" : "false"}});
}
