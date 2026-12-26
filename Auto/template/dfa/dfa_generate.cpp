// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。文字集合、状態数と文字列長の上限、brute を設定し、判定関数を生成する。
// 生成した dfa.hpp は dfa_solution.cpp で使う。このファイルの全文は生成ヘッダーにコメントとして残る。
#include <sirkit/synthesis/dfa.hpp>
#include <sirkit/synthesis/render_header.hpp>

#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <cstddef>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#endif

using namespace std;

// alphabet に入力に現れる文字を重複なく並べる。
// state_bound は判定に必要な状態数以上にする。大きいほど学習に時間がかかる。
constexpr std::string_view alphabet = "01";
constexpr std::size_t state_bound = 4; // 未一致、末尾が 1、末尾が 10、101 が出現済み

// brute が時間内に判定できる最大長（バイト数）。生成後の accepts に長さ制限はない。
constexpr std::size_t max_length = 6;

// 条件を満たすときだけ true を返す。空文字列も判定できるようにする。
bool brute(std::string_view word)
{
    return word.find("101") != std::string_view::npos;
}

// 出力の書式は dfa.hpp.in で変更する。以下で各欄に入れる値を作る。
int main(int argc, char **argv) try
{
    const auto result = sirkit::synthesis::learn_bounded_dfa(
        alphabet, state_bound, brute, {.max_word_length = max_length});
    const auto &dfa = result.automaton;
    std::cerr << dfa.state_count() << " states, " << result.oracle_calls << " queries, max length "
              << result.maximum_query_length << '\n';

    std::ostringstream accepting, transitions, cases;
    for (bool value : dfa.accepting())
        accepting << (value ? "true, " : "false, ");
    for (const auto &row : dfa.transitions())
    {
        transitions << "\n        {";
        for (auto state : row)
            transitions << state << ", ";
        transitions << "},";
    }
    // 文字コードを出力すれば引用符やバックスラッシュもそのまま扱える。
    for (std::size_t i = 0; i < alphabet.size(); ++i)
        cases << "\n        case " << static_cast<unsigned>(static_cast<unsigned char>(alphabet[i]))
              << ": state = next[state][" << i << "]; break;";

    sirkit::synthesis::render_header(argc, argv, {{"ACCEPTING", accepting.str()},
                                                 {"ALPHABET_SIZE", std::to_string(alphabet.size())},
                                                 {"TRANSITIONS", transitions.str()},
                                                 {"CASES", cases.str()}});
}
catch (const std::length_error &error)
{
    std::cerr << error.what() << " (state_bound = " << state_bound
              << ", max_length = " << max_length << ")\n";
    return 1;
}
