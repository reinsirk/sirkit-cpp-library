// SPDX-License-Identifier: CC0-1.0
// 提出用。入力した n に対応する答えを answers から取り出す。
#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#endif

// 1ファイルで提出するときは、次の行を oracle_batch.hpp の中身に置き換え、#pragma once は省く。
#include "oracle_batch.hpp"

using namespace std;

int main()
{
    std::size_t n;
    while (std::cin >> n)
        std::cout << sirkit_synthesized::answers.at(n) << '\n';
}
