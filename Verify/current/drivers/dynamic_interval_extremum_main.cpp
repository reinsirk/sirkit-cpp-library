// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <algorithm>
#include <cstddef>
#include <vector>

int main()
{
    int n{}, q{};
    verify_in >> n;
    std::vector<int> initial(n);
    for (int &a : initial)
    {
        verify_in >> a;
    }
    sirkit::DynamicIntervalExtremum<int> ranges(n);
    verify_in >> q;
    std::vector<std::size_t> id(q);
    for (int i = 0; i < q; ++i)
    {
        int type{}, x{};
        verify_in >> type >> x;
        if (type == 1)
        {
            int right{}, value{};
            verify_in >> right >> value;
            id[i] = ranges.insert(x - 1, right, value);
        }
        else if (type == 2)
        {
            ranges.erase(id[x - 1]);
        }
        else
        {
            const auto top = ranges.query(x - 1);
            const int a = initial[x - 1];
            verify_out << (top ? std::max(a, top->value) : a) << '\n';
        }
    }
}
