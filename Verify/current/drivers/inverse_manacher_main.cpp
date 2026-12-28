// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <vector>

int main()
{
    std::size_t n{};
    verify_in >> n;
    std::vector<int> odd(n);
    for (int &r : odd)
    {
        verify_in >> r;
        ++r;
    }
    const auto result = sirkit::inverse_manacher(odd);
    if (!result)
    {
        verify_out << "No\n";
        return 0;
    }
    verify_out << "Yes\n";
    for (std::size_t i = 0; i < n; ++i)
    {
        verify_out << (*result)[i] + 1 << (i + 1 == n ? '\n' : ' ');
    }
}
