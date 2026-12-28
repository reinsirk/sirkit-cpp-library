// SPDX-License-Identifier: CC0-1.0
#include "../Math/Convolution_Recurrence.cpp"
#include <iostream>

int main()
{
    // x[t]=x[t-1]+x[t-2], y[t]=2*x[t-1]。負の時刻の値は 0。
    auto x = sirkit::convolution_recurrence({{1, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}}, {{1, 1}, {2}}, {{0, 0, 0}, {0, 1, 1}});
    std::cout << x[0][5] << ' ' << x[1][5] << '\n'; // 8 10
}
