// SPDX-License-Identifier: CC0-1.0
// 提出用。入力した n から recurrence_term で第 n 項を求める。
#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <stdexcept>
#endif

// ビルド時に次の行を展開した build/recurrence_submit.cpp を提出する。
#include "recurrence.hpp"

using namespace std;

int main()
{
    std::uint64_t n;
    while (std::cin >> n)
        std::cout << sirkit_synthesized::recurrence_term(n) << '\n';
}
