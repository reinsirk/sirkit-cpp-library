// SPDX-License-Identifier: CC0-1.0
// 提出用。入力した n に対応する答えを answers から取り出す。
// 1ファイルで提出するときは、次の #include を生成した oracle_batch.hpp の中身に置き換える。
#include "oracle_batch.hpp"

#include <cstddef>
#include <iostream>

int main()
{
    std::size_t n;
    while (std::cin >> n)
        std::cout << sirkit_synthesized::answers.at(n) << '\n';
}
