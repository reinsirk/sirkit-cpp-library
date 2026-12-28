// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_INTERVAL_SCHEDULING_DEFINED
#include "../../../Algorithm/Interval_Scheduling.cpp"
#endif
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
void check(std::span<const sirkit::ScheduleInterval> intervals)
{
    std::size_t best_count = 0;
    std::int64_t best_weight = 0;
    const auto total = std::uint64_t{1} << intervals.size();
    for (std::uint64_t mask = 0; mask < total; ++mask)
    {
        std::size_t count = 0;
        std::int64_t weight = 0;
        bool feasible = true;
        for (std::size_t i = 0; i < intervals.size(); ++i)
        {
            if (((mask >> i) & 1U) == 0)
            {
                continue;
            }
            ++count;
            weight += intervals[i].weight;
            for (std::size_t j = 0; j < i; ++j)
            {
                if (((mask >> j) & 1U) && intervals[i].left < intervals[j].right &&
                    intervals[j].left < intervals[i].right)
                {
                    feasible = false;
                }
            }
        }
        if (feasible)
        {
            best_count = std::max(best_count, count);
            best_weight = std::max(best_weight, weight);
        }
    }

    const auto check_selection = [&](std::span<const std::size_t> selected) {
        auto last = std::numeric_limits<std::int64_t>::min();
        std::int64_t weight = 0;
        for (const auto id : selected)
        {
            assert(id < intervals.size());
            assert(last <= intervals[id].left);
            last = intervals[id].right;
            weight += intervals[id].weight;
        }
        return weight;
    };
    const auto selected = sirkit::interval_schedule_max_count(intervals);
    assert(selected.size() == best_count);
    assert(sirkit::StaticIntervalScheduling(intervals).max_count() == static_cast<int>(best_count));
    check_selection(selected);
    const auto weighted = sirkit::interval_schedule_max_weight(intervals);
    assert(weighted.weight == best_weight);
    assert(check_selection(weighted.indices) == best_weight);
}

template<class Exception, class Function>
void check_error(Function run)
{
    bool thrown = false;
    try
    {
        run();
    }
    catch (const Exception &)
    {
        thrown = true;
    }
    assert(thrown);
}

using Job = sirkit::ScheduleInterval;
using Query = sirkit::ScheduleQuery;
using Index = sirkit::StaticIntervalScheduling;

void check_windows(std::vector<Job> jobs, const std::vector<Query> &windows)
{
    const Index index(jobs);
    const auto batch = index.max_counts(windows);
    assert(batch.size() == windows.size());
    assert(index.size() == static_cast<int>(jobs.size()));
    assert(index.empty() == jobs.empty());
    const auto by_id = jobs;
    std::ranges::sort(jobs, {}, &Job::right);
    for (std::size_t i = 0; i < windows.size(); ++i)
    {
        const auto [left, right] = windows[i];
        auto free_at = left;
        int expected = 0;
        for (const auto &job : jobs)
        {
            if (free_at <= job.left && job.right <= right)
            {
                ++expected;
                free_at = job.right;
            }
        }
        assert(index.max_count(left, right) == expected);
        assert(batch[i] == expected);
        const auto chosen = index.schedule(left, right);
        assert(static_cast<int>(chosen.size()) == expected);
        free_at = left;
        for (const int id : chosen)
        {
            assert(0 <= id && id < index.size());
            assert(free_at <= by_id[id].left && by_id[id].right <= right);
            free_at = by_id[id].right;
        }
    }
}

// 同じ時刻では終了を先に処理する。終了順で前の仕事を探す実装とは独立な照合。
void check_events(const std::vector<Job> &jobs)
{
    std::vector<std::pair<std::int64_t, int>> events;
    for (int i = 0; i < static_cast<int>(jobs.size()); ++i)
    {
        events.emplace_back(jobs[i].left, i);
        events.emplace_back(jobs[i].right, ~i);
    }
    std::ranges::sort(events);
    std::size_t count = 0;
    std::int64_t gain = 0;
    std::vector<std::pair<std::size_t, std::int64_t>> take(jobs.size());
    for (const auto &[time, id] : events)
    {
        if (id < 0)
        {
            count = std::max(count, take[~id].first);
            gain = std::max(gain, take[~id].second);
        }
        else
        {
            take[id] = {count + 1, gain + jobs[id].weight};
        }
    }
    auto verify = [&](const auto &chosen) {
        auto last = std::numeric_limits<std::int64_t>::min();
        std::int64_t weight = 0;
        for (const auto id : chosen)
        {
            const Job &job = jobs.at(id);
            assert(last <= job.left);
            last = job.right;
            weight += job.weight;
        }
        return weight;
    };
    const auto short_jobs = sirkit::interval_schedule_max_count(jobs);
    assert(short_jobs.size() == count);
    verify(short_jobs);
    const auto best = sirkit::interval_schedule_max_weight(jobs);
    assert(best.weight == gain && verify(best.indices) == gain);
    const Index index(jobs);
    assert(index.max_count() == static_cast<int>(count));
    verify(index.schedule());
}

void check_distributions()
{
    using Time = std::int64_t;
    constexpr auto kMin = std::numeric_limits<Time>::min();
    constexpr auto kMax = std::numeric_limits<Time>::max();
    std::mt19937_64 rng(82026);

    // 端の外れ値を除くと、すき間のない整数列になる。
    std::vector<Job> compact{{kMin, kMin + 1}, {kMax - 1, kMax}};
    for (int i = -100; i <= 100; ++i)
    {
        compact.push_back({i, i + 1});
    }
    std::vector<Query> windows{{kMin, kMax}, {kMin + 2, kMax - 2}, {-99, 80}};
    for (const auto &job : compact)
    {
        windows.push_back({job.left, job.right});
        windows.push_back({job.right, job.right});
    }
    check_windows(compact, windows);

    // 空のバケツ、128個、129個、子を持つバケツ同士の境界を狙う。
    for (const int group : {16, 128, 129, 257})
    {
        std::vector<Job> jobs;
        std::vector<Query> queries;
        for (const int x : {0, 2, 3, 4, 127})
        {
            const auto base = static_cast<Time>(x) << 32;
            for (int i = 0; i < group; ++i)
            {
                const auto a = base + 3 * i;
                jobs.push_back({a, a + 5});
                queries.push_back({a, a + 5});
                queries.push_back({a - 1, a + 4});
                queries.push_back({a + 1, kMax});
            }
            queries.push_back({base - 1, kMax});
            queries.push_back({kMin, base + 3});
            queries.push_back({kMin, base - 1});
        }
        std::shuffle(jobs.begin(), jobs.end(), rng);
        check_windows(jobs, queries);
        check_events(jobs);
    }

    for (const int n : {7, 8, 9, 16, 17})
    {
        std::vector<Job> jobs;
        for (int i = 0; i < n; ++i)
        {
            jobs.push_back({i, i + 1, i - 2});
        }
        jobs.push_back({n - 7, n + 1, 90});
        jobs.push_back({0, n + 2, 80});
        check_events(jobs);
    }

    for (const int n : {2047, 2048, 2049, 4096})
    {
        std::vector<Job> jobs;
        std::vector<Query> queries;
        for (int i = 0; i < n; ++i)
        {
            const auto a = static_cast<Time>(rng() % n) - n / 2;
            jobs.push_back({a, a + 1 + static_cast<Time>(rng() % 90), static_cast<Time>(rng() % 777) - 200});
            queries.push_back({a, a + static_cast<Time>(rng() % n)});
        }
        check_events(jobs);
        queries.resize(100);
        check_windows(jobs, queries);

        // 大きい桁だけが変化する列と、同じ終了時刻を持つ列。
        for (int i = 0; i < n; ++i)
        {
            const auto x = static_cast<Time>(i) << 38;
            jobs[i] = {x, x + (Time{1} << 38), 11 - i % 14};
        }
        std::shuffle(jobs.begin(), jobs.end(), rng);
        check_events(jobs);
        jobs.front() = {kMin, kMin + 1};
        jobs.back() = {kMax - 1, kMax};
        check_events(jobs);
        check_windows(jobs, {{kMin, kMax}, {1, kMax}, {kMin, 0}, {kMax - 1, kMax}});
        for (int i = 1; i < n; ++i)
        {
            jobs[i] = {i, n + 1, 100 - i % 7};
        }
        check_events(jobs);
#ifndef SKIP_RUNTIME_CHECKS
        jobs.back().right = jobs.back().left;
        check_error<std::invalid_argument>([&] { (void)sirkit::interval_schedule_max_weight(jobs); });
#endif
    }
}

void check_static()
{
    constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    std::vector<Job> choices;
    std::vector<Query> queries;
    for (int a = -1; a <= 6; ++a)
    {
        for (int b = a; b <= 6; ++b)
        {
            queries.push_back({a, b});
            if (0 <= a && a < b && b <= 5)
            {
                choices.push_back({a, b, a - b});
            }
        }
    }
    // 6個の時刻から作れる全区間集合と、両端の外側を含む全照会。
    for (unsigned mask = 0; mask < (1U << choices.size()); ++mask)
    {
        std::vector<Job> jobs;
        for (std::size_t i = 0; i < choices.size(); ++i)
        {
            if ((mask >> i) & 1U)
            {
                jobs.push_back(choices[i]);
            }
        }
        check_windows(jobs, queries);
    }

    check_windows({{kMin, kMax}, {1, kMax}, {kMin, -1}, {kMin, -1}, {-1, 1}, {1, 3}, {1, 4}},
                  {{kMin, kMax}, {kMin, -1}, {1, 2}, {kMax, kMax}, {kMin, kMin}, {-1, kMax}});
    check_windows({{2, 3}, {0, 1}}, {});
    Index copy;
    {
        Index original(std::array{Job{3, 4}, Job{1, 3}, Job{0, 6}});
        copy = original;
        Index moved(std::move(original));
        assert((moved.schedule() == std::vector<int>{1, 0}));
        assert(original.empty() && original.max_count() == 0 && original.schedule().empty());
        assert(original.max_count(1, 4) == 0);
    }
    assert(copy.size() == 3 && copy.max_count() == 2);
    assert((copy.schedule() == std::vector<int>{1, 0}));

    std::mt19937_64 rng(260812);
    for (const int n : {63, 64, 255, 256, 257, 1024})
    {
        std::vector<Job> jobs;
        for (int i = 0; i < n; ++i)
        {
            jobs.push_back({2 * i - 1, 2 * i + 2});
        }
        std::vector<Query> windows;
        for (int i = 0; i < 256; ++i)
        {
            const auto x = static_cast<std::int64_t>(rng() % (2 * n));
            windows.push_back({x, x + static_cast<std::int64_t>(rng() % n)});
        }
        check_windows(jobs, windows);
        std::shuffle(jobs.begin(), jobs.end(), rng);
        jobs.push_back({kMin, kMin + 1});
        jobs.push_back({kMax - 1, kMax});
        windows.push_back({kMin, kMax});
        windows.push_back({kMax, kMax});
        windows.push_back({kMin, kMin});
        check_windows(jobs, windows);
        check_windows(jobs, std::vector<Query>(1000, {-1, n}));
    }
    check_error<std::length_error>([] {
        (void)sirkit::detail::schedule_index_size(static_cast<std::size_t>(std::numeric_limits<int>::max()) + 1);
    });
#ifndef SKIP_RUNTIME_CHECKS
    check_error<std::invalid_argument>([] { (void)Index(std::array{Job{0, 0}}); });
    check_error<std::invalid_argument>([&] { (void)copy.max_count(3, 2); });
    check_error<std::invalid_argument>([&] { (void)copy.schedule(2, 1); });
    check_error<std::invalid_argument>([&] { (void)copy.max_counts(std::array{Query{1, 0}}); });
#endif
}
} // namespace

int main()
{
    check_static();
    check_distributions();
    using Interval = sirkit::ScheduleInterval;
    constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    check({});
    check(std::array{Interval{-8, -3, -4}, Interval{-3, 1, -1}, Interval{1, 3, 0}});
    check(std::array{Interval{kMin, -1, kMax}, Interval{-1, 0, kMin}, Interval{0, kMax, 0}});
    check(std::array{Interval{0, 4, 10}, Interval{0, 2, 3}, Interval{2, 4, 2}, Interval{-1, 4, 1}});
    check(std::array{Interval{-1, 0}, Interval{0, 2}, Interval{2, 3}});
    std::mt19937 random(286003);
    for (int trial = 0; trial < 500; ++trial)
    {
        std::vector<Interval> intervals(random() % 12);
        for (auto &[left, right, weight] : intervals)
        {
            left = static_cast<std::int64_t>(random() % 21) - 10;
            right = left + 1 + static_cast<std::int64_t>(random() % 6);
            weight = static_cast<std::int64_t>(random() % 21) - 10;
        }
        check(intervals);
    }

    constexpr std::int64_t kLength = 200'000;
    std::vector<Interval> intervals;
    intervals.reserve(kLength);
    for (auto i = kLength; i > 0; --i)
    {
        intervals.push_back({i - 1, i, 1'000'000'000});
    }
    const auto result = sirkit::interval_schedule_max_weight(intervals);
    const auto count = sirkit::interval_schedule_max_count(intervals);
    const sirkit::StaticIntervalScheduling index(intervals);
    assert(index.max_count() == kLength);
    assert(index.max_count(5, kLength - 4) == kLength - 9);
    assert(index.schedule().size() == kLength);
    assert(result.weight == kLength * 1'000'000'000);
    assert(result.indices == count && count.size() == kLength);
    for (std::size_t i = 0; i < count.size(); ++i)
    {
        assert(count[i] == count.size() - i - 1);
    }

    check_error<std::overflow_error>([&] {
        (void)sirkit::interval_schedule_max_weight(std::array{Interval{0, 1, kMax}, Interval{1, 2, 1}});
    });
#ifndef SKIP_RUNTIME_CHECKS
    check_error<std::invalid_argument>([] {
        (void)sirkit::interval_schedule_max_count(std::array{Interval{0, 0}});
    });
    check_error<std::invalid_argument>([] {
        (void)sirkit::interval_schedule_max_weight(std::array{Interval{2, 1}});
    });
#endif
}
