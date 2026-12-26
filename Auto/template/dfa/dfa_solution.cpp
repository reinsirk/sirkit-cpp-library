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

// ビルド時に次の行を展開した build/dfa_submit.cpp を提出する。
#include "dfa.hpp"

using namespace std;

int main()
{
    std::string word;
    while (std::cin >> std::quoted(word))
        std::cout << sirkit_synthesized::accepts(word) << '\n';
}
