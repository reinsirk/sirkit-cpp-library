// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"
#include <cstddef>
#include <vector>

int main()
{
    std::size_t n = 0, q = 0;
    verify_in >> n >> q;
    std::vector<sirkit::ScheduleInterval> jobs(n);
    std::vector<sirkit::ScheduleQuery> queries(q);
    for (auto &job : jobs)
    {
        verify_in >> job.left >> job.right;
    }
    for (auto &query : queries)
    {
        verify_in >> query.left >> query.right;
    }
    const sirkit::StaticIntervalScheduling index(jobs);
    for (const int answer : index.max_counts(queries))
    {
        verify_out << answer << '\n';
    }
}
