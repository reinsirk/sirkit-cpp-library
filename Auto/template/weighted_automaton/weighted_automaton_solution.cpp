// SPDX-License-Identifier: CC0-1.0
// 提出用。入力文字列を weighted_evaluate に渡す。
#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#endif

// 1ファイルで提出するときは、次の行を weighted_automaton.hpp の中身に置き換え、#pragma once は省く。
#include "weighted_automaton.hpp"

using namespace std;

int main()
{
    std::string s;
    std::cin >> s;
    std::cout << sirkit_synthesized::weighted_evaluate(s) << '\n';
}
