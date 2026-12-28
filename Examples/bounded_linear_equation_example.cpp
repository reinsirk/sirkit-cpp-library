// SPDX-License-Identifier: CC0-1.0
#include "../Math/Bounded_Linear_Equation.cpp"
#include <iostream>

int main()
{
    // 0 <= x < 5, 0 <= y < 3 で 2x + 3y = 6 を満たすのは (3,0) と (0,2)。
    const sirkit::BoundedLinearVariable x{2, 5}, y{3, 3};
    std::cout << sirkit::count_bounded_linear_solutions(x, y, 6) << '\n';         // 2
    std::cout << sirkit::count_bounded_linear_solutions(x, y, {1, 2}, 6) << '\n'; // 3
    std::cout << sirkit::count_bounded_linear_solutions(x, y, {0, 4}, 6) << '\n'; // 8
}
