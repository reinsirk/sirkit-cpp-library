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

// 1ファイルで提出するときは、次の行を recurrence.hpp の中身に置き換え、#pragma once は省く。
#include "recurrence.hpp"

using namespace std;

int main()
{
    std::uint64_t n;
    while (std::cin >> n)
        std::cout << sirkit_synthesized::recurrence_term(n) << '\n';
}
