// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    std::size_t size = 0;
    std::uint64_t rank = 0;
    verify_in >> size >> rank;
    std::vector<std::int32_t> left(size), right(size);
    for (auto &value : left)
    {
        verify_in >> value;
    }
    for (auto &value : right)
    {
        verify_in >> value;
    }
    sirkit::sort_int32(left);
    sirkit::sort_int32(right);
    const auto product = [&](std::size_t i, std::size_t j) { return std::int64_t(left[i]) * right[j]; };
    verify_out << *sirkit::sorted_matrix_select(size, size, rank - 1, product) << '\n';
}
