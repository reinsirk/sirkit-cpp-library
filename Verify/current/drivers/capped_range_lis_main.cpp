// SPDX-License-Identifier: CC0-1.0
#include <cstdint>
#include <iostream>
#include <vector>

int main()
{
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    int n, q, limit;
    std::cin >> n >> q >> limit;
    std::vector<std::int64_t> values(n);
    for (auto &x : values)
    {
        std::cin >> x;
    }
    sirkit::CappedRangeLIS lis(values, limit);
    for (int i = 0; i < q; ++i)
    {
        int type, left;
        std::cin >> type >> left;
        if (type == 0)
        {
            std::int64_t value;
            std::cin >> value;
            lis.set(left, value);
        }
        else
        {
            int right;
            std::cin >> right;
            std::cout << lis.length(left, right) << '\n';
        }
    }
}
