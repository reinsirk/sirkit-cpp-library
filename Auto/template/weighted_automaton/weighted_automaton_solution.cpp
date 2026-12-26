// SPDX-License-Identifier: CC0-1.0
// 提出用。入力文字列を weighted_evaluate に渡す。
// 1ファイルで提出するときは、次の #include を生成した weighted_automaton.hpp の中身に置き換える。
#include "weighted_automaton.hpp"

#include <iostream>
#include <string>

int main()
{
    std::string s;
    std::cin >> s;
    std::cout << sirkit_synthesized::weighted_evaluate(s) << '\n';
}
