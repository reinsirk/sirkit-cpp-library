// SPDX-License-Identifier: CC0-1.0
// 提出用。入力した x を sparse_evaluate に渡す。
#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <cstdint>
#include <iostream>
#endif

// 1ファイルで提出するときは、次の行を sparse_interpolation.hpp の中身に置き換え、#pragma once は省く。
#include "sparse_interpolation.hpp"

using namespace std;

int main()
{
    std::int64_t x;
    while (std::cin >> x)
        std::cout << sirkit_synthesized::sparse_evaluate(x) << '\n';
}
