// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_DYNAMIC_TWO_MACHINE_INTERVAL_SCHEDULING_DEFINED
#include "../../../DataStructure/Dynamic_Two_Machine_Interval_Scheduling.cpp"
#endif
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <new>
#include <optional>
#include <random>
#include <set>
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
using Schedule = sirkit::DynamicTwoMachineIntervalScheduling;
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

// 選んだ集合を2台に割り当てられるか、各開始時刻での重なり数から調べる。
int brute_force(const std::vector<Interval> &jobs)
{
    int best = 0;
    for (unsigned mask = 1; mask < (1U << jobs.size()); ++mask)
    {
        if (std::popcount(mask) <= best)
        {
            continue;
        }
        bool ok = true;
        for (const auto &[start, finish] : jobs)
        {
            int depth = 0;
            for (std::size_t j = 0; j < jobs.size(); ++j)
            {
                if ((mask >> j & 1U) && jobs[j].first <= start && start < jobs[j].second)
                {
                    ++depth;
                }
            }
            if (depth > 2)
            {
                ok = false;
                break;
            }
        }
        if (ok)
        {
            best = std::popcount(mask);
        }
    }
    return best;
}

int reference(const Active &active, Time left, Time right)
{
    std::vector<Interval> jobs;
    for (const auto &job : active)
    {
        if (job && job->first >= left && job->second <= right)
        {
            jobs.push_back(*job);
        }
    }
    if (jobs.size() <= 8)
    {
        return brute_force(jobs);
    }
    // 開始順で追加し、3件重なったら最も遅く終了するものを取り消す。
    std::sort(jobs.begin(), jobs.end());
    std::multiset<Time> busy;
    int best = 0;
    for (auto [start, finish] : jobs)
    {
        while (!busy.empty() && *busy.begin() <= start)
        {
            busy.erase(busy.begin());
        }
        busy.insert(finish);
        if (busy.size() == 3)
        {
            busy.erase(std::prev(busy.end()));
        }
        else
        {
            ++best;
        }
    }
    return best;
}

void check(const Schedule &table, const Active &active, Time left = kMin, Time right = kMax)
{
    int size = 0;
    for (int id = 0; id < static_cast<int>(active.size()); ++id)
    {
        assert(table.contains(id) == active[id].has_value());
        size += active[id].has_value();
    }
    assert(table.size() == size);
    assert(!table.contains(-1) && !table.contains(static_cast<int>(active.size())));
    const int expected = reference(active, left, right);
    assert(table.max_count(left, right) == expected);
    const auto ids = table.schedule(left, right);
    if (left == kMin && right == kMax)
    {
        assert(table.max_count() == expected);
        assert(table.schedule() == ids);
    }
    assert(ids[0].size() + ids[1].size() == static_cast<std::size_t>(expected));
    std::vector<bool> selected(active.size());
    for (const auto &machine : ids)
    {
        Time now = left;
        for (const int id : machine)
        {
            assert(table.contains(id) && !selected[id]);
            selected[id] = true;
            assert(now <= active[id]->first);
            now = active[id]->second;
            assert(now <= right);
        }
    }
}

void enumerate(std::vector<Interval> &jobs)
{
    const Schedule table(jobs);
    const Active active(jobs.begin(), jobs.end());
    check(table, active);
    for (int left = 0; left <= 4; ++left)
    {
        for (int right = left; right <= 4; ++right)
        {
            check(table, active, left, right);
        }
    }
    if (jobs.size() == 5)
    {
        return;
    }
    for (int left = 0; left < 4; ++left)
    {
        for (int right = left + 1; right <= 4; ++right)
        {
            if (jobs.empty() || jobs.back() <= Interval{left, right})
            {
                jobs.emplace_back(left, right);
                enumerate(jobs);
                jobs.pop_back();
            }
        }
    }
}

void check_contract()
{
    const std::vector<Interval> jobs{{kMin, kMax}, {kMin, 0}, {0, kMax}, {kMin, kMax}};
    Schedule table(jobs, 4);
    Active active(jobs.begin(), jobs.end());
    check(table, active);
    check(table, active, kMin, kMin);
    check(table, active, kMax, kMax);
    check(table, active, kMin, 0);
    check(table, active, 0, kMax);
    check_error<std::length_error>([] { Schedule({}, -1); });
    check_error<std::length_error>([&] { Schedule(jobs, 3); });
    check_error<std::length_error>([] { Schedule({}, 0).insert(0, 1); });
    check_error<std::length_error>([&] { table.insert(0, 1); });
    table.erase(0);
    active[0].reset();
#ifndef SKIP_RUNTIME_CHECKS
    check_error<std::invalid_argument>([] { Schedule(std::vector<Interval>{{0, 0}}); });
    check_error<std::invalid_argument>([&] { table.insert(3, 2); });
    check_error<std::invalid_argument>([&] { table.max_count(kMax, kMin); });
    check_error<std::invalid_argument>([&] { table.schedule(3, 2); });
    check_error<std::out_of_range>([&] { table.erase(-1); });
    check_error<std::out_of_range>([&] { table.erase(0); });
    check_error<std::out_of_range>([&] { table.erase(4); });
#endif
    Schedule copy = table;
    const int id = copy.insert(kMin, 0);
    assert(id == 0);
    check(table, active);
    active[id] = Interval{kMin, 0};
    Schedule moved(std::move(copy));
    assert(copy.capacity() == 4 && moved.capacity() == 4);
    check(copy, {});
    check(moved, active);
    assert(copy.insert(0, 1) == 0);
    copy = std::move(moved);
    assert(moved.capacity() == 4);
    check(moved, {});
    check(copy, active);
    moved = copy;
    Schedule &alias = moved;
    moved = alias;
    moved = std::move(alias);
    check(moved, active);
    for (int i = 0; i < 4; ++i)
    {
        moved.erase(i);
    }
    check(moved, {});
    check(copy, active);
}

// 論文3.4節の例。1件の追加・削除で、異なる開始時刻からの2台目の結果が一斉に変わる。
void changing_second_finish()
{
    constexpr int m = 12;
    std::vector<Interval> jobs{{m, m + 1}, {2 * m + 2, 2 * m + 3}};
    for (int i = 0; i < m; ++i)
    {
        jobs.emplace_back(i, m + 2 + i);
        jobs.emplace_back(m + 2 + i, 2 * m + 4 + i);
    }
    Schedule table(jobs);
    Active active(jobs.begin(), jobs.end());
    const int id = table.insert(m + 1, 2 * m + 2);
    active.emplace_back(Interval{m + 1, 2 * m + 2});
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int left = 0; left < m; ++left)
        {
            for (int right = 2 * m; right <= 3 * m + 4; ++right)
            {
                check(table, active, left, right);
            }
        }
        if (pass == 0)
        {
            table.erase(id);
            active[id].reset();
        }
    }
}

void edits(int mode)
{
    std::mt19937 gen(53711);
    auto job = [&](int index) -> Interval
    {
        switch (mode)
        {
        case 0:
            // 同じ終了時刻でブロック境界をまたぐ。
            return {kMin, kMax};
        case 1:
            return {index, index + 1};
        case 2:
            return {kMin + Time(gen() % 10), kMax - Time(gen() % 10)};
        case 3:
        {
            const Time start = gen() % 7;
            return {start, start + 1 + Time(gen() % 4)};
        }
        default:
        {
            const Time start = gen() % 10000;
            return {start, start + 1 + Time(gen() % 100)};
        }
        }
    };
    Schedule table;
    Active active;
    std::vector<int> ids;
    for (int i = 0; i < 900; ++i)
    {
        if (ids.empty() || i < 300 || (i < 550 && gen() % 2))
        {
            const auto interval = job(i);
            const int id = table.insert(interval.first, interval.second);
            ids.push_back(id);
            if (id == static_cast<int>(active.size()))
            {
                active.emplace_back(interval);
            }
            else
            {
                assert(!active[id]);
                active[id] = interval;
            }
        }
        else
        {
            auto &id = ids[gen() % ids.size()];
            table.erase(id);
            active[id].reset();
            id = ids.back();
            ids.pop_back();
        }
        if (i % 7 == 0 || ids.size() <= 16)
        {
            check(table, active);
            auto [left, right] = job(i);
            left = std::min(left, job(i / 2).first);
            check(table, active, left, right);
        }
    }
}

// 更新に必要な確保を1回ずつ失敗させる。失敗しても登録状態は変わらず、同じ操作を再試行できる。
template <class Edit>
void allocation_failures(const Schedule &initial, const Active &active, Edit edit)
{
    Schedule expected = initial;
    const int wanted = edit(expected);
    const int before = allocations;
    for (int budget = 0;; ++budget)
    {
        bool success = false;
        {
            Schedule table = initial;
            fail_after = budget;
            try
            {
                assert(edit(table) == wanted);
                success = true;
            }
            catch (const std::bad_alloc &)
            {
                fail_after = -1;
                check(table, active);
                assert(table.schedule() == initial.schedule());
                assert(edit(table) == wanted);
            }
            fail_after = -1;
            assert(table.schedule() == expected.schedule());
            assert(table.max_count() == expected.max_count());
        }
        assert(allocations == before);
        if (success)
        {
            return;
        }
    }
}

void check_rollback()
{
    Schedule table;
    Active active;
    for (int i = 0; i < 16; ++i)
    {
        table.insert(i, i + 1);
        active.emplace_back(Interval{i, i + 1});
    }
    const auto add = [](Schedule &s) { return s.insert(-1, 1); };
    allocation_failures(table, active, add);
    allocation_failures(table, active, [](Schedule &s) { s.erase(5); return -1; });
    table.erase(3);
    active[3].reset();
    allocation_failures(table, active, add);
}
}

int main()
{
    std::vector<Interval> jobs;
    enumerate(jobs);
    check_contract();
    changing_second_finish();
    for (int mode = 0; mode < 5; ++mode)
    {
        edits(mode);
    }
    check_rollback();
}
