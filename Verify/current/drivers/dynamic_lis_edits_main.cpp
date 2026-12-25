// SPDX-License-Identifier: CC0-1.0
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>

int main()
{
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    std::size_t n, q, capacity;
    std::cin >> n >> q >> capacity;
    std::vector<std::int64_t> a(n);
    for (auto &x : a)
    {
        std::cin >> x;
    }
    sirkit::DynamicLIS lis(a, capacity);
    std::cout << lis.length() << '\n';
    for (std::size_t j = 0; j < q; ++j)
    {
        int op;
        std::size_t pos;
        std::cin >> op >> pos;
        if (op == 1)
        {
            lis.erase(pos);
        }
        else
        {
            std::int64_t x;
            std::cin >> x;
            if (op == 0)
            {
                lis.insert(pos, x);
            }
            else
            {
                lis.set(pos, x);
            }
        }
        std::cout << lis.length() << '\n';
    }
}
