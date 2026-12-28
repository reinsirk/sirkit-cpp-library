// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstdint>
#include <vector>

int main()
{
    int n = 0;
    verify_in >> n;
    std::vector<std::int64_t> prices(n);
    for (int i = 0; i < n; ++i)
    {
        verify_in >> prices[i];
        // 整数の狭義増加条件を、日の添字を引いて非減少条件に変える。
        prices[i] -= i;
    }
    verify_out << sirkit::isotonic_regression_l1(prices).cost << '\n';
}
