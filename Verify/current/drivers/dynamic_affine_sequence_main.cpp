// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    int n{}, q{};
    if (!(verify_in >> n >> q))
    {
        return 0;
    }
    std::vector<std::uint32_t> initial(n);
    for (auto &value : initial)
    {
        verify_in >> value;
    }
    sirkit::DynamicAffineSequence sequence(initial);
    sequence.reserve(static_cast<std::size_t>(n) + q);
    for (int i = 0; i < q; ++i)
    {
        int type{}, left{};
        verify_in >> type >> left;
        if (type == 0)
        {
            std::uint32_t value{};
            verify_in >> value;
            sequence.insert(left, value);
        }
        else if (type == 1)
        {
            sequence.erase(left);
        }
        else
        {
            int right{};
            verify_in >> right;
            if (type == 2)
            {
                sequence.reverse(left, right);
            }
            else if (type == 3)
            {
                std::uint32_t a{}, b{};
                verify_in >> a >> b;
                sequence.apply(left, right, a, b);
            }
            else
            {
                verify_out << sequence.sum(left, right) << '\n';
            }
        }
    }
}
