// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    std::size_t n{}, q{};
    verify_in >> n >> q;
    std::vector<std::int32_t> sequence(n);
    for (auto &value : sequence)
    {
        verify_in >> value;
    }
    std::vector<std::pair<std::size_t, std::size_t>> ranges(q);
    for (auto &[left, right] : ranges)
    {
        verify_in >> left >> right;
    }
    for (const auto length : sirkit::static_range_lis_lengths(sequence, ranges))
    {
        verify_out << length << '\n';
    }
}
