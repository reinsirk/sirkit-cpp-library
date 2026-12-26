// SPDX-License-Identifier: CC0-1.0
#include "../Math/ModInt.cpp"
#include <iostream>

int main()
{
    using Mint = sirkit::ModInt998244353;
    Mint ways = 1;
    for (int i = 1; i <= 3; ++i) ways = ways * (6 - i) / i;
    std::cout << ways.val() << '\n'; // 5 個から 3 個選ぶ場合の数は 10。

    using Residue = sirkit::DynamicModInt<0>;
    Residue::set_mod(8);
    std::cout << (Residue{7} / 3).val() << '\n'; // 3 × 5 を 8 で割ると 7 余る。
}
