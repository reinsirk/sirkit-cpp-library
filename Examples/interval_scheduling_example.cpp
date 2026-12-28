// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Interval_Scheduling.cpp"
#include <array>
#include <cassert>
#include <cstddef>
#include <vector>

int main()
{
    const std::array intervals{
        sirkit::ScheduleInterval{0, 2, 3},
        sirkit::ScheduleInterval{1, 4, 10},
        sirkit::ScheduleInterval{2, 4, 4},
    };
    const auto count = sirkit::interval_schedule_max_count(intervals);
    assert((count == std::vector<std::size_t>{0, 2}));
    const auto best = sirkit::interval_schedule_max_weight(intervals);
    assert(best.weight == 10 && best.indices == std::vector<std::size_t>{1});
    const sirkit::StaticIntervalScheduling index(intervals);
    assert(index.size() == 3 && !index.empty());
    assert(index.max_count() == 2 && index.max_count(1, 3) == 0);
    assert((index.schedule() == std::vector<int>{0, 2}));
    assert((index.schedule(2, 4) == std::vector<int>{2}));
    const std::array windows{sirkit::ScheduleQuery{0, 4}, sirkit::ScheduleQuery{1, 3}};
    assert((index.max_counts(windows) == std::vector<int>{2, 0}));
}
