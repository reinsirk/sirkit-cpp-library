// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    std::size_t order{};
    verify_in >> order;
    std::vector<std::vector<std::uint32_t>> matrix(order, std::vector<std::uint32_t>(order));
    for (auto &row : matrix)
    {
        for (auto &value : row)
        {
            verify_in >> value;
        }
    }
    verify_out << sirkit::hafnian_mod_998244353(matrix) << '\n';
}
