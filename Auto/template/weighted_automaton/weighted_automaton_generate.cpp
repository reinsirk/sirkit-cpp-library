// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。文字集合、長さの上限、brute を設定し、DP の評価関数を生成する。
// 生成した weighted_automaton.hpp は weighted_automaton_solution.cpp で使う。このファイルの全文は生成ヘッダーにコメントとして残る。
#include <atcoder/modint.hpp>
#include <sirkit/synthesis/render_header.hpp>
#include <sirkit/synthesis/weighted_automaton.hpp>

#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <iostream>
#include <string_view>
#endif

using namespace std;

namespace synth = sirkit::synthesis;
using Field = atcoder::modint998244353; // sirkit::ModInt998244353 も使える。

// 問題に合わせて文字集合、愚直解に渡せる長さ、愚直解を変更する。
constexpr std::string_view alphabet = "ab";
// 空文字列からこの長さまで、brute が時間内に答えられる上限を指定する。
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

int main(int argc, char **argv)
{
    const auto result = synth::recover_weighted_automaton<Field>(
        alphabet, brute, {.max_query_length = max_length});
    std::cerr << result.automaton.state_count() << " states, " << result.oracle_calls
              << " queries, max length " << result.maximum_query_length << '\n';
    // 出力に補助関数を追加するときは weighted_automaton.hpp.in の @BODY@ の後に書く。
    synth::render_header(argc, argv, {{"BODY", synth::emit_weighted_automaton_cpp(result.automaton)}});
}
