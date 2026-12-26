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

// ビルド時に次の行を展開した build/weighted_automaton_submit.cpp を提出する。
#include "weighted_automaton.hpp"

using namespace std;

int main()
{
    std::string s;
    std::cin >> s;
    std::cout << sirkit_synthesized::weighted_evaluate(s) << '\n';
}
