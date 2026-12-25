// SPDX-License-Identifier: CC0-1.0
#include "../DataStructure/Dynamic_Interval_Scheduling.cpp"

#include <cassert>
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    const std::vector<std::pair<std::int64_t, std::int64_t>> jobs{{0, 4}, {1, 2}, {4, 6}};
    sirkit::DynamicIntervalScheduling bookings(4, jobs);
    assert(bookings.capacity() == 4 && bookings.size() == 3);
    assert(bookings.max_count() == 2);

    const int id = bookings.insert(2, 4);
    assert(bookings.contains(id));
    assert(bookings.max_count() == 3);
    assert((bookings.schedule() == std::vector{1, id, 2}));
    assert(bookings.max_count(2, 6) == 2);
    assert((bookings.schedule(2, 6) == std::vector{id, 2}));

    bookings.erase(id);
    assert(!bookings.contains(id));
    assert(bookings.max_count() == 2);
}
