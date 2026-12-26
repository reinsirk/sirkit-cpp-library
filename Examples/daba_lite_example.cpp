// SPDX-License-Identifier: CC0-1.0
#include "../DataStructure/DABA_Lite.cpp"
#include <algorithm>
#include <iostream>
#include <limits>

int main()
{
    sirkit::DabaLite q(3, std::numeric_limits<int>::max(), [](int a, int b) { return std::min(a, b); });
    for (int x : {2, 5, 4, 6, 1})
    {
        if (q.full())
        {
            q.pop_front();
        }
        q.push_back(x);
        if (q.full())
        {
            std::cout << q.all_prod() << '\n';
        }
    }
}
