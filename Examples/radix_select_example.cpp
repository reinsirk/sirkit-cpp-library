// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Radix_Select.cpp"
#include <cassert>
#include <cstdint>
#include <vector>

int main()
{
    const std::vector<std::int64_t> a{9, -5, 2, 2, 8, 4};
    assert(sirkit::radix_select(a, 0) == -5);
    assert(sirkit::radix_select(a, 1) == 2);
    assert(!sirkit::radix_select(a, a.size()));
    // Take the two central ranks before converting to a floating point value.
    const auto lo = *sirkit::radix_select(a, (a.size() - 1) / 2);
    const auto hi = *sirkit::radix_select(a, a.size() / 2);
    assert(lo / 2.0 + hi / 2.0 == 3.0);
    assert(a.front() == 9);
}
