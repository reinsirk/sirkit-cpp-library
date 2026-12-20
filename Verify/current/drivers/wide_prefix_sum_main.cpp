// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>
#include <vector>

int main()
{
    int n{}, q{};
    verify_in >> n >> q;
    std::vector<std::int64_t> a(n);
    for (auto &x : a) verify_in >> x;
    sirkit::WidePrefixSum sums(a);
    while (q--)
    {
        int t{}, i{}, x{};
        verify_in >> t >> i >> x;
        if (t == 0) sums.add(i, x);
        else verify_out << sums.sum(i, x) << '\n';
    }
}
