// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    int n = 0, m = 0, q = 0;
    verify_in >> n >> m >> q;
    std::vector<std::pair<std::int64_t, std::int64_t>> events(m);
    for (auto &[left, right] : events)
    {
        verify_in >> left >> right;
        ++right;
    }
    const sirkit::DynamicIntervalScheduling schedule(m, events);
    for (int i = 0; i < q; ++i)
    {
        std::int64_t left = 0, right = 0;
        verify_in >> left >> right;
        verify_out << schedule.max_count(left, right + 1) << '\n';
    }
}
