// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>
#include <numeric>
#include <vector>

int main()
{
    int n = 0;
    verify_in >> n;
    std::vector<int> values(n);
    for (int &value : values)
    {
        verify_in >> value;
    }
    const auto counts = sirkit::adjacent_repeat_counts_by_period(values, 1);
    verify_out << std::accumulate(counts.begin(), counts.end(), std::int64_t{0}) << '\n';
}
