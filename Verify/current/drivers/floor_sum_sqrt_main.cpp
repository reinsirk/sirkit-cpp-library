// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>

int main()
{
    int cases = 0;
    verify_in >> cases;
    while (cases-- > 0)
    {
        std::uint32_t n = 0, a = 0;
        verify_in >> n >> a;
        verify_out << sirkit::sum_floor_sqrt_mod(n, a, 998244353) << '\n';
    }
}
