// SPDX-License-Identifier: CC0-1.0
// 提出用。入力した x を sparse_evaluate に渡す。
// 1ファイルで提出するときは、次の #include を生成した sparse_interpolation.hpp の中身に置き換える。
#include "sparse_interpolation.hpp"

#include <cstdint>
#include <iostream>

int main()
{
    std::int64_t x;
    while (std::cin >> x)
        std::cout << sirkit_synthesized::sparse_evaluate(x) << '\n';
}
