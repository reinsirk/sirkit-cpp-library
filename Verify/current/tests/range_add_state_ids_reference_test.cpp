// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Range_Add_State_Ids.cpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

template <class Error, class Operation>
static void check_error(Operation operation)
{
    bool caught = false;
    try
    {
        operation();
    }
    catch (const Error &)
    {
        caught = true;
    }
    assert(caught);
}

int main()
{
    using State = sirkit::RangeAddStateIds::state_type;
    sirkit::RangeAddStateIds empty;
    assert(empty.size() == 0 && empty.id() == 0 && empty.add(0, 0, 7) == 0);
    sirkit::RangeAddStateIds one(1);
    assert(one.add(0, 1, 0) == 0);
    constexpr auto kLow = std::numeric_limits<std::int64_t>::min();
    assert(one.add(0, 1, kLow) != 0);
    assert(one.add(0, 1, kLow) == 0);
    check_error<std::out_of_range>(
        [&]
        {
            one.add(1, 0, 1);
        });
    check_error<std::out_of_range>(
        [&]
        {
            one.add(0, 2, 1);
        });
    assert(sirkit::detail::checked_range_add_node_id(std::numeric_limits<State>::max()) ==
           std::numeric_limits<State>::max());
    if constexpr (sizeof(std::size_t) > sizeof(State))
    {
        const auto excess = static_cast<std::size_t>(std::numeric_limits<State>::max()) + 1;
        check_error<std::length_error>(
            [&]
            {
                (void)sirkit::detail::checked_range_add_node_id(excess);
            });
    }
    constexpr auto kHuge = std::numeric_limits<std::uint64_t>::max();
    sirkit::RangeAddStateIds wide(kHuge);
    const auto baseline = wide.add(0, kHuge, 1);
    wide.add(0, kHuge / 2, -1);
    assert(wide.add(kHuge / 2, kHuge, -1) == 0);
    assert(wide.add(0, kHuge, 1) == baseline);

    assert(empty.empty() && empty.state_count() == 1);
    empty.restore(0);
    check_error<std::out_of_range>(
        [&]
        {
            empty.restore(1);
        });
    one.restore(1);
    assert(one.add(0, 1, kLow) == 0);
    assert(one.state_count() == 2);
    sirkit::RangeAddStateIds two(2);
    assert(two.add(0, 2, kLow) == 1);
    const auto branch = two.add(0, 1, kLow);
    assert(branch == 2 && two.add(1, 2, kLow) == 0);
    two.restore(1);
    assert(two.add(0, 1, kLow) == branch);
    auto small = two;
    small.restore(0);
    assert(small.add(0, 2, 3) == 3 && two.state_count() == 3);

    // Odd widths all give the same signature under a 2^63 increment.
    for (const auto left : {0, 2})
    {
        sirkit::RangeAddStateIds conflict(7);
        const auto from = conflict.add(0, 1, kLow);
        conflict.restore(0);
        assert(conflict.add(left, 3, kLow) != from && conflict.state_count() == 3);
        assert(conflict.add(left, 3, kLow) == 0);
    }
    // Even widths hide the change of the high bit in the increment itself.
    for (const auto right : {2, 4})
    {
        sirkit::RangeAddStateIds conflict(7);
        const auto from = conflict.add(0, right, 3);
        conflict.restore(0);
        assert(conflict.add(0, right, kLow + 3) != from);
        assert(conflict.add(0, right, kLow) == from);
    }

    // Two identical signatures do not imply equality. Force a collision after
    // several saved states, then introduce boundaries in non-sorted order.
    const auto held = wide.add(20, 30, 8);
    const auto distinct = wide.add(0, 2, kLow);
    assert(distinct != held);
    assert(wide.add(0, 2, kLow) == held);
    const auto late = wide.add(kHuge - 2, kHuge - 1, -1);
    wide.restore(0);
    assert(wide.add(0, kHuge, 1) == baseline);
    for (std::uint64_t i = 31; i < 297; ++i)
    {
        wide.add(i, kHuge, 1);
    }
    wide.restore(held);
    assert(wide.add(kHuge - 2, kHuge - 1, -1) == late);
    const auto count = wide.state_count();
    check_error<std::out_of_range>(
        [&]
        {
            wide.restore(static_cast<State>(count));
        });
    assert(wide.id() == late && wide.state_count() == count);

    auto copy = wide;
    copy.restore(0);
    assert(copy.add(0, kHuge, 1) == baseline && wide.id() == late);
    auto moved = std::move(copy);
    assert(copy.empty() && copy.state_count() == 1 && copy.id() == 0);
    assert(moved.add(20, 30, 8) == held);
    copy = std::move(moved);
    assert(moved.empty() && moved.id() == 0);
    assert(copy.add(0, 2, kLow) == distinct);
    moved = copy;
    moved.restore(late);
    assert(copy.id() == distinct);

    // Arrive at one state through two permuted histories. A repeated restore
    // eventually switches to the exact tree and must preserve all old IDs.
    sirkit::RangeAddStateIds many(65537);
    constexpr int kSteps = 520;
    for (int i = 0; i < kSteps; ++i)
    {
        many.add(i, i + 1, 1);
    }
    const auto all = many.id();
    many.restore(0);
    for (int i = kSteps - 1; i > 0; --i)
    {
        many.add(i, i + 1, 1);
    }
    const auto before = many.id();
    for (int attempt = 0; attempt < 8; ++attempt)
    {
        many.restore(before);
        assert(many.add(0, 1, 1) == all && many.state_count() == 2 * kSteps);
    }
    assert(many.add(0, kSteps, -1) == 0);

    // The first comparison reaches an older nonzero state on the other branch.
    sirkit::RangeAddStateIds split(40);
    auto state = split.add(0, 12, 3);
    split.restore(0);
    split.add(0, 4, 3);
    assert(split.add(4, 12, 3) == state);
    const auto saved = split;
    split.restore(0);
    split.add(5, 8, 7);
    split = saved;
    assert(split.add(0, 12, -3) == 0);

    std::mt19937 random(797778);
    for (int test = 0; test < 180; ++test)
    {
        const auto n = 1 + random() % 51;
        sirkit::RangeAddStateIds states(n);
        std::vector<std::uint64_t> values(n);
        std::map<std::vector<std::uint64_t>, State> ids{{values, 0}};
        std::map<State, std::vector<std::uint64_t>> arrays{{0, values}};
        const auto check = [&](std::size_t left, std::size_t right, std::int64_t delta)
        {
            for (std::size_t i = left; i < right; ++i)
            {
                values[i] += static_cast<std::uint64_t>(delta);
            }
            const auto actual = states.add(left, right, delta);
            assert(ids.try_emplace(values, actual).first->second == actual);
            assert(arrays.try_emplace(actual, values).first->second == values);
            assert(states.id() == actual && states.state_count() == arrays.size());
        };
        for (int step = 0; step < 120; ++step)
        {
            if (step % 7 == 0)
            {
                const auto id = static_cast<State>(random() % states.state_count());
                states.restore(id);
                values = arrays.at(id);
                assert(states.id() == id);
            }
            const auto left = random() % (n + 1), right = random() % (n + 1);
            const auto [first, last] = std::minmax(left, right);
            const auto delta = static_cast<int>(random() % 7) - 3;
            const auto previous = states.id();
            check(first, last, delta);
            if (step % 3 == 0)
            {
                check(first, last, -delta);
                assert(states.id() == previous);
            }
        }
    }
}
