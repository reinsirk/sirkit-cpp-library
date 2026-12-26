// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。文字集合、状態数の上限、brute を設定し、判定関数を生成する。
// 生成した dfa.hpp は dfa_solution.cpp で使う。このファイルの全文は生成ヘッダーにコメントとして残る。
#include <sirkit/synthesis/dfa.hpp>
#include <sirkit/synthesis/render_header.hpp>

#include <cstddef>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

// alphabet に入力に現れる文字を重複なく並べる。
// state_bound は判定に必要な状態数以上にする。大きいほど学習に時間がかかる。
constexpr std::string_view alphabet = "01";
constexpr std::size_t state_bound = 4; // 未一致、末尾が 1、末尾が 10、101 が出現済み

// 条件を満たすときだけ true を返す。空文字列も判定できるようにする。
bool brute(std::string_view word)
{
    return word.find("101") != std::string_view::npos;
}

// 出力の書式は dfa.hpp.in で変更する。以下で各欄に入れる値を作る。
int main(int argc, char **argv)
{
    const auto result = sirkit::synthesis::learn_bounded_dfa(alphabet, state_bound, brute);
    const auto &dfa = result.automaton;
    std::cerr << dfa.state_count() << " states, " << result.oracle_calls << " queries\n";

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
