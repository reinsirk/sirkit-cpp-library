// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>
#include <vector>

int main()
{
    int n;
    verify_in >> n;
    std::vector<std::int32_t> a(n);
    for (auto& x : a) verify_in >> x;
    sirkit::sort_int32(a);
    verify_out.fixed(1) << (a[(n - 1) / 2] + a[n / 2]) / 2.0 << '\n';
}
