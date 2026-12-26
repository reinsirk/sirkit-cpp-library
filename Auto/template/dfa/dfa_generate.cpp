// SPDX-License-Identifier: CC0-1.0
// ビルド時に実行。文字集合、状態数の上限、brute を設定し、判定関数を生成する。
// 生成した dfa.hpp は dfa_solution.cpp で使う。このファイルは提出しない。
#include <sirkit/synthesis/dfa.hpp>

#include <cstddef>
#include <iostream>
#include <string_view>

// 問題に合わせて文字集合、状態数の上限、判定関数を変更する。
constexpr std::string_view alphabet = "01";
constexpr std::size_t state_bound = 4; // 未一致、末尾が 1、末尾が 10、101 が出現済み

bool brute(std::string_view word)
{
    return word.find("101") != std::string_view::npos;
}

int main()
{
    const auto result = sirkit::synthesis::learn_bounded_dfa(alphabet, state_bound, brute);
    const auto &dfa = result.automaton;
    std::cerr << dfa.state_count() << " states, " << result.oracle_calls << " queries\n";

    std::cout << R"cpp(// SPDX-License-Identifier: CC0-1.0
#pragma once
#include <array>
#include <cstddef>
#include <stdexcept>
#include <string_view>

namespace sirkit_synthesized
{
inline bool accepts(std::string_view word)
{
)cpp";
    std::cout << "    static constexpr bool accepting[] = {";
    for (bool value : dfa.accepting())
        std::cout << (value ? "true, " : "false, ");
    std::cout << "};\n    static constexpr std::array<std::size_t, " << alphabet.size() << "> next[] = {\n";
    for (const auto &row : dfa.transitions())
    {
        std::cout << "        {";
        for (auto state : row)
            std::cout << state << ", ";
        std::cout << "},\n";
    }
    std::cout << R"cpp(    };
    std::size_t state = 0;
    for (unsigned char symbol : word)
    {
        switch (symbol)
        {
)cpp";
    // 文字コードを出力すれば引用符やバックスラッシュもそのまま扱える。
    for (std::size_t i = 0; i < alphabet.size(); ++i)
        std::cout << "        case " << static_cast<unsigned>(static_cast<unsigned char>(alphabet[i]))
                  << ": state = next[state][" << i << "]; break;\n";
    std::cout << R"cpp(        default: throw std::invalid_argument("symbol outside DFA alphabet");
        }
    }
    return accepting[state];
}
} // namespace sirkit_synthesized
)cpp";
}
