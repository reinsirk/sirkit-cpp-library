// SPDX-License-Identifier: CC0-1.0
// 提出用。入力した n から recurrence_term で第 n 項を求める。
// 1ファイルで提出するときは、次の #include を生成した recurrence.hpp の中身に置き換える。
#include "recurrence.hpp"

#include <cstdint>
#include <iostream>

int main()
{
    std::uint64_t n;
    while (std::cin >> n)
        std::cout << sirkit_synthesized::recurrence_term(n) << '\n';
}
