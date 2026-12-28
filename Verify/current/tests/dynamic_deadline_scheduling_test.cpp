// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_DYNAMIC_DEADLINE_SCHEDULING_DEFINED
#include "../../../DataStructure/Dynamic_Deadline_Scheduling.cpp"
#endif
#include <algorithm>
#include <bit>
#include <cassert>
#include <cstdint>
#include <limits>
#include <optional>
#include <random>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Plan = sirkit::DynamicDeadlineScheduling;
using Value = std::int64_t;
using Job = std::pair<Value, Value>;
using Active = std::vector<std::optional<Job>>;
constexpr Value kMax = std::numeric_limits<Value>::max();
constexpr Value kMin = std::numeric_limits<Value>::min();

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

// 仕事を1件ずつ次の日に置き、実行可能な部分集合をすべて列挙する。
Value exhaustive(const Active &jobs)
{
    std::vector<Value> sums(1U << jobs.size(), -1);
    sums[0] = 0;
    for (unsigned mask = 0; mask < sums.size(); ++mask)
    {
        if (sums[mask] < 0)
        {
            continue;
        }
        const int day = std::popcount(mask) + 1;
        for (unsigned id = 0; id < jobs.size(); ++id)
        {
            if (jobs[id] && !(mask >> id & 1U) && jobs[id]->first >= day && jobs[id]->second > 0)
            {
                sums[mask | (1U << id)] = sums[mask] + jobs[id]->second;
            }
        }
    }
    return *std::max_element(sums.begin(), sums.end());
}

// 報酬の高い仕事から順に、締切に間に合う最後の空き日に割り当て直す。
void check(const Plan &plan, const Active &jobs)
{
    const int n = static_cast<int>(jobs.size());
    assert(plan.capacity() == n);
    assert(!plan.contains(-1) && !plan.selected(n));
    std::vector<int> order;
    std::set<int> free;
    for (int id = 0; id < n; ++id)
    {
        assert(plan.contains(id) == jobs[id].has_value());
        if (jobs[id])
        {
            order.push_back(id);
        }
        free.insert(id + 1);
    }
    assert(plan.size() == static_cast<int>(order.size()));
    std::stable_sort(order.begin(), order.end(), [&](int a, int b)
                     { return jobs[a]->second > jobs[b]->second; });
    std::vector<bool> chosen(n);
    Value total = 0;
    for (int id : order)
    {
        const auto [deadline, profit] = *jobs[id];
        if (deadline < 1 || profit <= 0)
        {
            continue;
        }
        auto it = free.upper_bound(static_cast<int>(std::min<Value>(n, deadline)));
        if (it != free.begin())
        {
            free.erase(--it);
            total += profit;
            chosen[id] = true;
        }
    }
    assert(plan.max_profit() == total);
    if (n <= 8)
    {
        assert(exhaustive(jobs) == total);
    }
    std::vector<int> expected;
    for (int id = 0; id < n; ++id)
    {
        assert(plan.selected(id) == chosen[id]);
        if (chosen[id])
        {
            expected.push_back(id);
        }
    }
    std::stable_sort(expected.begin(), expected.end(), [&](int a, int b)
                     { return std::min<Value>(n, jobs[a]->first) < std::min<Value>(n, jobs[b]->first); });
    const auto actual = plan.schedule();
    assert(actual == expected);
    for (int i = 0; i < static_cast<int>(actual.size()); ++i)
    {
        assert(jobs[actual[i]]->first >= i + 1);
    }
}

void contracts()
{
    const std::vector<Job> jobs{{1, 3}, {1, 3}, {2, 2}};
    check_error<std::length_error>([] { Plan invalid(-1); });
    check_error<std::length_error>([] { Plan invalid(std::numeric_limits<int>::max()); });
    check_error<std::length_error>([&] { Plan invalid(2, jobs); });
    Plan empty(0);
    check_error<std::length_error>([&] { empty.insert(3, 5); });
    check(empty, {});

    Plan plan(3, jobs);
    check_error<std::length_error>([&] { plan.insert(1, 0); });
    check(plan, {jobs[0], jobs[1], jobs[2]});
    auto copy = plan;
    copy.erase(0);
    check(copy, {std::nullopt, jobs[1], jobs[2]});
#ifndef SKIP_RUNTIME_CHECKS
    check_error<std::out_of_range>([&] { copy.erase(0); });
    check_error<std::out_of_range>([&] { copy.replace(-1, 2, 5); });
    check_error<std::out_of_range>([&] { copy.erase(3); });
    check_error<std::out_of_range>([&] { copy.replace(0, 1, 3); });
    check(copy, {std::nullopt, jobs[1], jobs[2]});
#endif
    const int id = copy.insert(kMax, 1);
    assert(id == 0);
    check(copy, {Job{kMax, 1}, jobs[1], jobs[2]});
    check(plan, {jobs[0], jobs[1], jobs[2]});
    empty = copy;
    Plan moved(std::move(copy));
    check(copy, {});
    moved.replace(0, kMin, 1);
    plan = std::move(moved);
    check(moved, {});
    check(plan, {Job{kMin, 1}, jobs[1], jobs[2]});
    check(empty, {Job{kMax, 1}, jobs[1], jobs[2]});
}

void overflow()
{
    Plan plan(4);
    plan.insert(1, kMax);
    plan.insert(1, kMax);
    plan.insert(2, kMin);
    assert(plan.max_profit() == kMax);
    plan.insert(4, 1);
    check_error<std::overflow_error>([&] { plan.max_profit(); });
    plan.replace(3, 4, kMax);
    plan.replace(2, 2, kMax);
    check_error<std::overflow_error>([&] { plan.max_profit(); });
    assert((plan.schedule() == std::vector{0, 2, 3}));
    plan.erase(0);
    assert((plan.schedule() == std::vector{1, 2, 3}));
    plan.replace(2, 3, 2);
    check_error<std::overflow_error>([&] { plan.max_profit(); });
    plan.erase(3);
    check_error<std::overflow_error>([&] { plan.max_profit(); });
    plan.replace(1, 1, kMax - 2);
    assert(plan.max_profit() == kMax);
    plan.erase(1);
    plan.erase(2);
    assert(plan.max_profit() == 0);
}

void random_updates(int n, bool concentrated)
{
    std::mt19937 random(363 + n);
    Plan plan(n);
    Active jobs(n);
    for (int step = 0; step < 700; ++step)
    {
        int id = static_cast<int>(random() % n);
        const Value deadline = concentrated ? std::max(1, n / 3) : static_cast<int>(random() % (n + 5)) - 2;
        const Value profit = static_cast<int>(random() % (concentrated ? 17 : 11)) - 2;
        if (!jobs[id])
        {
            id = plan.insert(deadline, profit);
            assert(0 <= id && id < n && !jobs[id]);
            jobs[id] = Job{deadline, profit};
        }
        else if (random() % 4 == 0)
        {
            plan.erase(id);
            jobs[id].reset();
        }
        else
        {
            plan.replace(id, deadline, profit);
            jobs[id] = Job{deadline, profit};
        }
        check(plan, jobs);
    }
}

void reprice_all()
{
    // 同じ締切で報酬を上下させ、同額のときのID順と選択・選外の境界を調べる。
    const std::vector<Job> candidates{{1, 1}, {1, 2}, {2, 1}, {2, 2}, {4, 1}, {4, 2}};
    for (int code = 0; code < 6 * 6 * 6 * 6; ++code)
    {
        int value = code;
        std::vector<Job> initial(4);
        for (Job &job : initial)
        {
            job = candidates[value % 6];
            value /= 6;
        }
        Plan plan(4, initial);
        Active jobs(initial.begin(), initial.end());
        for (int id = 0; id < 4; ++id)
        {
            const auto [day, original] = initial[id];
            for (Value profit : {Value{3}, Value{1}, Value{0}, original})
            {
                plan.replace(id, day, profit);
                jobs[id] = Job{day, profit};
                check(plan, jobs);
            }
        }
    }
}

void large_heaps()
{
    constexpr int n = 100000, d = n / 2, count = 128;
    constexpr Value profit = 1000000000;
    Plan plan(n, std::vector<Job>(n, {d, profit}));
    for (int id = 0; id < count; ++id)
    {
        plan.erase(id);
        assert(plan.selected(d + id));
        assert(plan.max_profit() == d * profit);
    }
    for (int i = 0; i < count; ++i)
    {
        const int id = plan.insert(d, profit + 1);
        assert(plan.selected(id));
        assert(plan.max_profit() == d * profit + i + 1);
    }
    for (int id = 0; id < count; ++id)
    {
        plan.replace(id, n, profit + 1);
        // 報酬の上乗せ分は全件が既に獲得済み。締切を延ばすごとに通常の1件が加わる。
        assert(plan.max_profit() == (d + id + 1) * profit + count);
    }
    const auto result = plan.schedule();
    assert(result.size() == d + count);
    for (int i = 0; i < d + count; ++i)
    {
        assert(result[i] == (i < d ? i + count : i - d));
    }
}

void tight_prefixes()
{
    // 1日目と3日目が満杯。2日目の仕事を消しても1日目の待機組は選べない。
    std::vector<Job> jobs{{1, 20}, {1, 19}, {2, 9}, {3, 8}, {3, 7}, {6, 1}};
    Plan plan(6, jobs);
    plan.erase(2);
    assert((plan.schedule() == std::vector{0, 3, 4, 5}));
    plan.replace(4, 1, 22);
    assert((plan.schedule() == std::vector{4, 3, 5}));
    plan.replace(3, 0, 100);
    assert((plan.schedule() == std::vector{4, 5}));

    // 同じ仕事を異なる順番で登録し、どの時点でも得られる報酬を確認する。
    std::mt19937 random(363);
    for (int i = 0; i < 30; ++i)
    {
        std::shuffle(jobs.begin(), jobs.end(), random);
        Plan permuted(6, jobs);
        check(permuted, Active(jobs.begin(), jobs.end()));
        assert(permuted.max_profit() == 38);
    }
}
}

int main()
{
    contracts();
    overflow();
    tight_prefixes();
    reprice_all();
    large_heaps();
    for (const int n : {1, 2, 3, 4, 5, 7, 8, 9, 16, 17, 31, 65, 127})
    {
        random_updates(n, false);
        random_updates(n, true);
    }
}
