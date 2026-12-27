// SPDX-License-Identifier: CC0-1.0
#include "../DataStructure/Dynamic_Deadline_Scheduling.cpp"

#include <cassert>
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    const std::vector<std::pair<std::int64_t, std::int64_t>> jobs{{1, 6}, {2, 4}};
    sirkit::DynamicDeadlineScheduling plan(3, jobs);
    assert(plan.capacity() == 3 && plan.size() == 2);
    const int id = plan.insert(1, 8);
    assert(plan.max_profit() == 12);
    assert(!plan.selected(0));
    assert((plan.schedule() == std::vector{id, 1}));
    plan.replace(0, 3, 6);
    assert(plan.max_profit() == 18);
    assert((plan.schedule() == std::vector{id, 1, 0}));
    plan.erase(id);
    assert(!plan.contains(id));
    assert(plan.max_profit() == 10);
}
