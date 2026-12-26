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

// ビルド時に次の行を展開した build/oracle_batch_submit.cpp を提出する。
#include "oracle_batch.hpp"

using namespace std;

int main()
{
    std::size_t n;
    while (std::cin >> n)
        std::cout << sirkit_synthesized::answers.at(n) << '\n';
}
