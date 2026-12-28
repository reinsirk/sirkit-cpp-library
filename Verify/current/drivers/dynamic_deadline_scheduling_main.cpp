// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    int n = 0, q = 0;
    verify_in >> n >> q;
    std::vector<std::pair<std::int64_t, std::int64_t>> jobs(n);
    for (auto &job : jobs)
    {
        verify_in >> job.first;
    }
    for (auto &job : jobs)
    {
        verify_in >> job.second;
    }
    sirkit::DynamicDeadlineScheduling schedule(n, jobs);
    for (int i = 0; i < q; ++i)
    {
        int id = 0;
        std::int64_t deadline = 0, profit = 0;
        verify_in >> id >> deadline >> profit;
        schedule.replace(id - 1, deadline, profit);
        verify_out << schedule.max_profit() << '\n';
    }
}
