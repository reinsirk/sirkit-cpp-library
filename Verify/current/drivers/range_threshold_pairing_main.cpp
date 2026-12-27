// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <vector>

int main()
{
    int n{};
    verify_in >> n;
    std::vector<int> a(n);
    for (auto &value : a)
    {
        verify_in >> value;
    }
    const sirkit::RangeThresholdPairing pairing(a, [](int x, int y)
                                                {
                                                    return 2 * x <= y;
                                                });
    int q{};
    verify_in >> q;
    while (q--)
    {
        int l{}, r{};
        verify_in >> l >> r;
        verify_out << pairing.max_pairs(l - 1, r) << '\n';
    }
}
