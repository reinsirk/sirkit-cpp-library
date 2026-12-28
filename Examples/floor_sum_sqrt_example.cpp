// SPDX-License-Identifier: CC0-1.0
#include "../Math/Floor_Sum_Sqrt.cpp"
#include <iostream>

int main()
{
    std::cout << sirkit::sum_floor_sqrt(3, 2) << '\n'; // 1 + 2 + 4 = 7
    std::cout << sirkit::sum_floor_sqrt(4, 9) << '\n'; // 3 + 6 + 9 + 12 = 30

    // 和が64ビットを超えても、余りを直接求められる。
    std::cout << sirkit::sum_floor_sqrt_mod(1'000'000'000, 1'000'000'000, 998244353) << '\n'; // 471707364
}
