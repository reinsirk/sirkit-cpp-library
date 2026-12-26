// SPDX-License-Identifier: CC0-1.0
// 提出用。入力した x を sparse_evaluate に渡す。
#if __has_include(<bits/stdc++.h>)
#include <bits/stdc++.h>
#else
#include <cstdint>
#include <iostream>
#endif

// ビルド時に次の行を展開した build/sparse_interpolation_submit.cpp を提出する。
#include "sparse_interpolation.hpp"

using namespace std;

int main()
{
    std::int64_t x;
    while (std::cin >> x)
        std::cout << sirkit_synthesized::sparse_evaluate(x) << '\n';
}
