// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。文字集合、長さの上限、brute を設定し、DP の評価関数を生成する。
// 生成した weighted_automaton.hpp は weighted_automaton_solution.cpp で使う。このファイルは提出しない。
#include <atcoder/modint.hpp>
#include <sirkit/synthesis/weighted_automaton.hpp>

#include <iostream>
#include <string_view>

namespace synth = sirkit::synthesis;
using Field = atcoder::modint998244353; // sirkit::ModInt998244353 も使える。

// 問題に合わせて文字集合、愚直解に渡せる長さ、愚直解を変更する。
constexpr std::string_view alphabet = "ab";
constexpr std::size_t max_length = 8;

Field brute(std::string_view s)
{
    Field answer = 0;
    for (std::size_t i = 0; i < s.size(); ++i)
        for (std::size_t j = i + 1; j < s.size(); ++j)
            if (s[i] == 'a' && s[j] == 'b')
                ++answer;
    return answer;
}

int main()
{
    const auto result = synth::recover_weighted_automaton<Field>(
        alphabet, brute, {.max_query_length = max_length});
    std::cerr << result.automaton.state_count() << " states, " << result.oracle_calls
              << " queries, max length " << result.maximum_query_length << '\n';
    std::cout << synth::emit_weighted_automaton_cpp(result.automaton);
}
