// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    std::size_t n{}, q{};
    verify_in >> n >> q;
    std::vector<std::int64_t> values(n);
    for (auto &x : values)
    {
        verify_in >> x;
    }
    sirkit::RangeAssignDivideSum ranges(values);
    for (std::size_t i = 0; i < q; ++i)
    {
        int type{};
        std::size_t l{}, r{};
        verify_in >> type >> l >> r;
        --l;
        if (type == 3)
        {
            verify_out << ranges.sum(l, r) << '\n';
        }
        else
        {
            std::int64_t x{};
            verify_in >> x;
            if (type == 1)
            {
                ranges.divide(l, r, x);
            }
            else
            {
                ranges.assign(l, r, x);
            }
        }
    }
}
