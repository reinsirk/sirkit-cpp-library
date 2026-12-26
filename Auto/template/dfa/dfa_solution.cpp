// SPDX-License-Identifier: CC0-1.0
// 提出用。入力文字列を accepts で判定する。
#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <array>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#endif

// 1ファイルで提出するときは、次の行を dfa.hpp の中身に置き換え、#pragma once は省く。
#include "dfa.hpp"

using namespace std;

int main()
{
    std::string word;
    while (std::cin >> std::quoted(word))
        std::cout << sirkit_synthesized::accepts(word) << '\n';
}
