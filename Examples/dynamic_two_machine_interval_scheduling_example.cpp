// SPDX-License-Identifier: CC0-1.0
#include "../DataStructure/Dynamic_Two_Machine_Interval_Scheduling.cpp"

#include <cassert>
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    const std::vector<std::pair<std::int64_t, std::int64_t>> jobs{{0, 3}, {1, 4}, {2, 5}};
    sirkit::DynamicTwoMachineIntervalScheduling bookings(jobs);
    assert(bookings.max_count() == 2);

    const int id = bookings.insert(3, 5);
    assert(bookings.contains(id) && bookings.size() == 4);
    assert(bookings.max_count() == 3);
    const auto plan = bookings.schedule();
    assert((plan[0] == std::vector{1}));
    assert((plan[1] == std::vector{0, id}));
    assert(bookings.max_count(3, 5) == 1);
    const auto late = bookings.schedule(3, 5);
    assert(late[0].empty() && late[1] == std::vector{id});

    bookings.erase(id);
    assert(!bookings.contains(id));
    assert(bookings.max_count() == 2);
}
