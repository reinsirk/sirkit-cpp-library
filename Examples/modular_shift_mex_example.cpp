// SPDX-License-Identifier: CC0-1.0
#include "../Math/Modular_Shift_Mex.cpp"

#include <cassert>
#include <iostream>

int main()
{
    sirkit::ModularShiftMex values(2, 3, 1);
    values.insert(0);
    values.insert(2);
    assert(values.contains(2) && !values.contains(1));
    assert(values.mex_at(0) == 1 && values.mex_at(1) == 2);
    std::cout << values.sum() << '\n'; // 3
    assert(values.mex_at(2) == 0); // 総和に含めない時刻も指定できる。

    values.erase(0);
    values.insert(1);
    std::cout << values.sum() << '\n'; // 1

    values.clear();
    assert(values.empty());
}
