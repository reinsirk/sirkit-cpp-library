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
    for (auto &value : values)
    {
        verify_in >> value;
    }
    std::vector<sirkit::RectangleLISQuery> ranges(q);
    for (auto &range : ranges)
    {
        verify_in >> range.right >> range.maximum;
    }
    for (const auto length : sirkit::rectangle_lis_lengths(values, ranges))
    {
        verify_out << length << '\n';
    }
}
