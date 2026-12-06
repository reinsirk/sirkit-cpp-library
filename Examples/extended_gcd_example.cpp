// SPDX-License-Identifier: CC0-1.0
#include "../Math/Extended_Gcd.cpp"

#include <cassert>

int main()
{
    const auto [gcd, x, y] = sirkit::extended_gcd(30, -18);
    assert(gcd == 6);
    assert(30 * x - 18 * y == 6);
}
