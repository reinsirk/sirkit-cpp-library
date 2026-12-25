// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_DYNAMIC_INTERVAL_SCHEDULING_DEFINED
#include "../../../DataStructure/Dynamic_Interval_Scheduling.cpp"
#endif
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <new>
#include <optional>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
std::atomic<int> fail_after{-1};
std::atomic<int> allocations{0};
}

void *operator new(std::size_t bytes)
{
    if (fail_after == 0)
    {
        throw std::bad_alloc();
    }
    if (fail_after > 0)
    {
        --fail_after;
    }
    if (auto *p = std::malloc(bytes ? bytes : 1))
    {
        ++allocations;
        return p;
    }
    throw std::bad_alloc();
}

void *operator new[](std::size_t bytes)
{
    return ::operator new(bytes);
}

void operator delete(void *p) noexcept
{
    if (p)
    {
        --allocations;
        std::free(p);
    }
}

void operator delete(void *p, std::size_t) noexcept
{
    ::operator delete(p);
}

void operator delete[](void *p) noexcept
{
    ::operator delete(p);
}

void operator delete[](void *p, std::size_t) noexcept
{
    ::operator delete(p);
}

namespace
{
using Schedule = sirkit::DynamicIntervalScheduling;
using Time = std::int64_t;
using Interval = std::pair<Time, Time>;
using Active = std::vector<std::optional<Interval>>;
constexpr Time kMin = std::numeric_limits<Time>::min();
constexpr Time kMax = std::numeric_limits<Time>::max();

template <class Exception, class Operation>
void check_error(Operation operation)
{
    try
    {
        operation();
        assert(false);
    }
    catch (const Exception &)
    {
    }
}

int brute_force(const Active &active)
{
    int best = 0;
    for (int mask = 0; mask < (1 << active.size()); ++mask)
    {
        int count = 0;
        bool feasible = true;
        for (int i = 0; i < static_cast<int>(active.size()) && feasible; ++i)
        {
            if (((mask >> i) & 1) == 0)
            {
                continue;
            }
            if (!active[i])
            {
                feasible = false;
                break;
            }
            ++count;
            for (int j = 0; j < i; ++j)
            {
                if (((mask >> j) & 1) && active[j]->first < active[i]->second && active[i]->first < active[j]->second)
                {
                    feasible = false;
                    break;
                }
            }
        }
        if (feasible)
        {
            best = std::max(best, count);
        }
    }
    return best;
}

void compare(const Schedule &schedule, const Active &active)
{
    assert(schedule.capacity() == static_cast<int>(active.size()));
    assert(!schedule.contains(-1) && !schedule.contains(schedule.capacity()));
    std::vector<int> order;
    for (int i = 0; i < schedule.capacity(); ++i)
    {
        assert(schedule.contains(i) == active[i].has_value());
        if (active[i])
        {
            order.push_back(i);
        }
    }
    assert(schedule.size() == static_cast<int>(order.size()));
    std::ranges::sort(order, {}, [&](int id)
    {
        return std::pair{active[id]->second, id};
    });
    const auto select = [&](Time left, Time right)
    {
        std::vector<int> selected;
        for (int id : order)
        {
            if (active[id]->first >= left && active[id]->second <= right)
            {
                selected.push_back(id);
                left = active[id]->second;
            }
        }
        return selected;
    };
    assert(schedule.max_count() == static_cast<int>(select(kMin, kMax).size()));
    assert(schedule.schedule() == select(kMin, kMax));
    const auto check_window = [&](Time left, Time right)
    {
        const auto expected = select(left, right);
        assert(schedule.max_count(left, right) == static_cast<int>(expected.size()));
        assert(schedule.schedule(left, right) == expected);
    };
    check_window(kMin, kMax);
    check_window(-5, 18);
    if (!order.empty())
    {
        const auto [a, b] = *active[order[order.size() / 2]];
        check_window(a, b);
        check_window(b, b);
        check_window(kMin, b - 1);
        check_window(a + 1, kMax);
    }
    if (active.size() <= 7)
    {
        assert(schedule.max_count() == brute_force(active));
    }
}

void boundaries()
{
    check_error<std::length_error>([] { Schedule table(0); });
    const std::array<Interval, 2> repeated = {{{kMin, kMax}, {kMin, kMax}}};
    check_error<std::length_error>([&] { Schedule table(1, repeated); });
    Schedule table(2, repeated);
    check_error<std::length_error>([&] { table.insert(-1, 1); });
    assert(table.schedule() == std::vector<int>{0});
    table.erase(0);
#ifndef SKIP_RUNTIME_CHECKS
    check_error<std::out_of_range>([&] { table.erase(0); });
    check_error<std::out_of_range>([&] { table.erase(-1); });
    check_error<std::out_of_range>([&] { table.erase(2); });
    check_error<std::invalid_argument>([&] { table.insert(1, 1); });
    check_error<std::invalid_argument>([&] { (void)table.max_count(1, 0); });
    check_error<std::invalid_argument>([&] { (void)table.schedule(1, 0); });
    check_error<std::invalid_argument>([]
    {
        const std::array<Interval, 1> reversed = {{{kMax, kMin}}};
        Schedule bad(1, reversed);
    });
#endif
    assert(table.size() == 1 && table.schedule() == std::vector<int>{1});
    const int id = table.insert(kMin, kMax);
    assert(id == 0 && table.max_count() == 1);
    Schedule large(std::numeric_limits<int>::max());
    large.insert(kMin, kMin + 1);
    large.insert(kMin + 1, kMax - 1);
    large.insert(kMax - 1, kMax);
    assert(large.max_count() == 3 && !large.contains(std::numeric_limits<int>::max() - 1));

    const std::vector<Interval> movies{{123, 86399}, {1, 86400}, {86399, 86400}};
    Schedule example(3, movies);
    assert(example.max_count() == 2);
    const std::vector<Interval> jobs{{0, 3}, {2, 4}, {3, 5}, {4, 6}, {5, 7}};
    Schedule sequence(8, jobs);
    assert(sequence.max_count() == 3);
    sequence.erase(3);
    assert(sequence.max_count() == 3);
    sequence.erase(2);
    assert(sequence.max_count() == 2);
    auto copy = sequence;
    const int a = copy.insert(3, 5);
    assert(a == 2 && copy.max_count() == 3 && sequence.max_count() == 2);
    example = sequence;
    Schedule moved(std::move(example));
    assert(example.size() == 0 && moved.schedule() == sequence.schedule());
    example.insert(-1, 1);
    example = std::move(copy);
    assert(copy.size() == 0 && example.max_count() == 3);
}

// 定員の小さい表を代入したら、変更前の表の作業領域も解放する。
void release_after_assignment()
{
    const std::array<Interval, 4> jobs = {{{0, 1}, {1, 2}, {2, 3}, {3, 4}}};
    const Schedule empty(1);
    const int before = allocations;
    Schedule table(4, jobs);
    assert(table.max_count() == 4 && allocations > before);
    table = empty;
    assert(table.capacity() == 1 && table.size() == 0 && allocations == before);

    Schedule original(4, jobs);
    Schedule moved(std::move(original));
    assert(original.size() == 0 && moved.max_count() == 4);
    moved = Schedule(1);
    assert(moved.capacity() == 1 && moved.size() == 0 && allocations == before);
}

void random_edits(int n, int steps, std::uint64_t seed, int shape)
{
    std::mt19937_64 rng(seed);
    const auto interval = [&](int i) -> Interval
    {
        const Time a = static_cast<Time>(rng() % (2 * n));
        const Time b = static_cast<Time>(rng() % 10);
        switch (shape)
        {
        case 0:
            return {a, a + b + 1};
        case 1:
            return {a, a + 1 + n / 8};
        case 2:
            return {i, i + 1 + b};
        case 3:
            return {-i, -i + 1 + b};
        case 4:
            return {kMin + b, kMax - a};
        default:
            return (rng() & 1) ? Interval{kMin + a, kMin + a + b + 1}
                               : Interval{kMax - a - b - 1, kMax - a};
        }
    };
    Active active(n);
    std::vector<int> ids;
    std::vector<Interval> initial;
    for (int i = 0; i < n / 2; ++i)
    {
        initial.push_back(interval(i - n / 2));
        active[i] = initial.back();
        ids.push_back(i);
    }
    Schedule schedule(n, initial);
    compare(schedule, active);
    for (int i = 0; i < steps; ++i)
    {
        if (ids.empty() || (schedule.size() < n && (rng() & 1)))
        {
            const auto job = interval(i);
            const auto id = schedule.insert(job.first, job.second);
            assert(0 <= id && id < n && !active[id]);
            active[id] = job;
            ids.push_back(id);
        }
        else
        {
            const auto j = rng() % ids.size();
            const auto id = ids[j];
            schedule.erase(id);
            active[id].reset();
            ids[j] = ids.back();
            ids.pop_back();
        }
        if (n <= 512 || i % 64 == 0 || i + 1 == steps)
        {
            compare(schedule, active);
        }
    }
}

// 先頭の1区間を出し入れするたびに、それまで選ばれた全ての区間が入れ替わる。
void alternating_chain()
{
    constexpr int n = 512;
    std::vector<Interval> jobs;
    std::vector<int> even, odd{n};
    for (int i = 0; i < n; ++i)
    {
        jobs.emplace_back(i, i + 2);
        (i % 2 ? odd : even).push_back(i);
    }
    Schedule schedule(n + 1, jobs);
    for (int i = 0; i <= n; ++i)
    {
        const auto id = schedule.insert(-1, 1);
        assert(id == n && schedule.max_count() == n / 2 + 1);
        assert(schedule.schedule() == odd);
        assert(schedule.max_count(0, n + 1) == n / 2);
        schedule.erase(id);
        assert(schedule.max_count() == n / 2);
        assert(schedule.schedule() == even);
    }
}

// 同じ変更を確保箇所ごとに失敗させ、元のIDと解を確認してから再試行する。
template <class Prepare, class Edit>
void allocation_failures(Prepare prepare, Edit edit)
{
    for (int budget = 0;; ++budget)
    {
        const int before = allocations;
        bool passed = false;
        {
            auto schedule = prepare();
            auto original = schedule;
            auto expected = original;
            edit(expected);
            fail_after = budget;
            try
            {
                edit(schedule);
                passed = true;
            }
            catch (const std::bad_alloc &)
            {
                fail_after = -1;
                assert(schedule.size() == original.size());
                assert(schedule.schedule() == original.schedule());
                assert(schedule.max_count() == original.max_count());
                for (int id = 0; id < schedule.capacity(); ++id)
                {
                    assert(schedule.contains(id) == original.contains(id));
                }
                edit(schedule);
            }
            fail_after = -1;
            assert(schedule.size() == expected.size());
            assert(schedule.schedule() == expected.schedule());
            assert(schedule.max_count() == expected.max_count());
        }
        assert(allocations == before);
        if (passed)
        {
            break;
        }
    }
}

void exceptions()
{
    const auto make = [](int n)
    {
        std::vector<Interval> jobs;
        for (int i = 0; i < n; ++i)
        {
            jobs.emplace_back(i, i + n / 6);
        }
        return Schedule(n + 1, jobs);
    };
    const auto add = [](Schedule &schedule) { schedule.insert(3, 4); };
    allocation_failures([&] { return make(64); }, add);
    allocation_failures([&]
    {
        auto table = make(128);
        table.erase(33);
        return table;
    }, add);
    allocation_failures([&] { return make(128); }, [](Schedule &schedule) { schedule.erase(7); });
    allocation_failures([&]
    {
        auto table = make(64);
        for (int i = 0; i < 32; ++i)
        {
            const int id = table.insert(i, i + 1);
            table.erase(id);
        }
        return table;
    }, add);
    auto source = make(128);
    allocation_failures([&] { return make(16); }, [&](Schedule &schedule) { schedule = source; });
}
}

int main()
{
    boundaries();
    release_after_assignment();
    for (int n : {1, 2, 3, 7, 8, 16, 31, 64, 127})
    {
        for (int kind = 0; kind < 6; ++kind)
        {
            random_edits(n, 100 + 2 * n, std::uint64_t{184467} + n * 101 + kind, kind);
        }
    }
    alternating_chain();
    // 同じ長さの区間をずらして多くの遷移を作り、平衡化と、世代を保った領域の回収を通す。
    random_edits(256, 640, 59133, 1);
    random_edits(16384, 600, 59127, 1);
    exceptions();
}
