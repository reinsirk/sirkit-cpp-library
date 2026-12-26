// SPDX-License-Identifier: CC0-1.0
// 提出用。入力文字列を accepts で判定する。
// 1ファイルで提出するときは、次の #include を生成した dfa.hpp の中身に置き換える。
#include "dfa.hpp"

#include <iomanip>
#include <iostream>
#include <string>

int main()
{
    std::string word;
    while (std::cin >> std::quoted(word))
        std::cout << sirkit_synthesized::accepts(word) << '\n';
}
