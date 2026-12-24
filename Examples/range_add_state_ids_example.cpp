// SPDX-License-Identifier: CC0-1.0
#include "../DataStructure/Range_Add_State_Ids.cpp"
#include <cassert>
#include <utility>

int main()
{
    sirkit::RangeAddStateIds states(4);
    assert(states.size() == 4 && !states.empty());
    assert(states.id() == 0 && states.state_count() == 1);

    const auto whole = states.add(0, 4, 3); // {3, 3, 3, 3}
    states.restore(0);
    const auto first = states.add(0, 1, 3); // {3, 0, 0, 0}
    const auto split = states.add(1, 4, 3); // {3, 3, 3, 3}
    assert(split == whole && states.state_count() == 3);

    states.restore(first);
    auto copy = states;
    copy.add(0, 1, -3);
    assert(copy.id() == 0 && states.id() == first);

    auto moved = std::move(copy);
    assert(copy.empty() && copy.state_count() == 1);
    moved.restore(whole);
    assert(moved.id() == split);
}
