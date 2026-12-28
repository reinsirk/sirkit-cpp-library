// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_SEGMENT_TREE_DIVIDE_CONQUER_DEFINED
#include "../../../Algorithm/Segment_Tree_Divide_Conquer.cpp"
#endif
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <random>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
using Timeline = sirkit::SegmentTreeDivideConquer<int>;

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

std::vector<int> sums(const Timeline &timeline)
{
    int sum = 0;
    std::vector<int> result;
    timeline.run([&](int x) { sum += x; },
                 [&](int x) { sum -= x; },
                 [&](int t)
                 {
                     assert(t == static_cast<int>(result.size()));
                     result.push_back(sum);
                 });
    assert(sum == 0);
    return result;
}

void boundaries()
{
    check_error<std::length_error>([] { Timeline invalid(-1); });
    Timeline empty(0);
    empty.add(0, 0, 1);
    assert(empty.size() == 0 && sums(empty).empty());
    Timeline timeline(5);
    timeline.add(5, 5, 1);
    assert(sums(timeline) == std::vector<int>(5));
    timeline.reserve(4);
    timeline.add(0, 5, 2);
    timeline.add(0, 3, 7);
    timeline.add(0, 3, 7);
    timeline.add(3, 4, -9);
    assert(timeline.size() == 4);
    check_error<std::length_error>([&] { timeline.reserve(std::numeric_limits<std::size_t>::max()); });
#ifndef SKIP_RUNTIME_CHECKS
    check_error<std::out_of_range>([&] { timeline.add(-1, 1, 0); });
    check_error<std::out_of_range>([&] { timeline.add(2, 1, 0); });
    check_error<std::out_of_range>([&] { timeline.add(5, 6, 0); });
#endif
    const std::vector<int> expected{16, 16, 16, -7, 2};
    assert(sums(timeline) == expected);
    Timeline copy(timeline);
    timeline.add(3, 5, 10);
    assert((sums(timeline) == std::vector{16, 16, 16, 3, 12}));
    assert(sums(copy) == expected);
    empty = copy;
    Timeline moved(std::move(copy));
    assert(sums(moved) == expected && sums(empty) == expected);
    assert(copy.time_count() == 5 && copy.size() == 0);
    copy.add(0, 1, 3);
    assert((sums(copy) == std::vector{3, 0, 0, 0, 0}));
    timeline = std::move(moved);
    assert(moved.time_count() == 5 && moved.size() == 0);
    assert(sums(timeline) == expected);
    timeline.clear();
    assert(timeline.time_count() == 5 && timeline.size() == 0);
    timeline.add(2, 3, -5);
    assert((sums(timeline) == std::vector{0, 0, -5, 0, 0}));
    Timeline huge(std::numeric_limits<int>::max());
    huge.add(huge.time_count() - 1, huge.time_count(), 5);
    assert(huge.size() == 1);
}

void inspect_all(int t_count, std::mt19937 &rng)
{
    Timeline timeline(t_count);
    std::vector<std::pair<int, int>> intervals;
    for (int l = 0; l < t_count; ++l)
    {
        for (int r = l + 1; r <= t_count; ++r)
        {
            intervals.emplace_back(l, r);
        }
    }
    std::shuffle(intervals.begin(), intervals.end(), rng);
    for (int i = 0; i < static_cast<int>(intervals.size()); ++i)
    {
        const auto [left, right] = intervals[i];
        timeline.add(left, right, i);
    }

    int next = 0;
    std::vector<bool> active(intervals.size());
    std::vector<int> stack;
    auto apply = [&](int id)
    {
        assert(!active[id]);
        active[id] = true;
        stack.push_back(id);
    };
    auto undo = [&](int id)
    {
        assert(stack.back() == id && active[id]);
        active[id] = false;
        stack.pop_back();
    };
    auto answer = [&](int t)
    {
        assert(t == next++);
        for (std::size_t id = 0; id < intervals.size(); ++id)
        {
            const auto [l, r] = intervals[id];
            assert(active[id] == (l <= t && t < r));
        }
    };

    timeline.run(apply, undo, answer);
    assert(next == t_count && stack.empty());
    next = 0;
    timeline.run(apply, [&] { undo(stack.back()); }, answer);
    assert(next == t_count && stack.empty());
    next = 0;
    timeline.run_with_rollback([&] { return stack.size(); }, apply,
                               [&](std::size_t saved)
                               {
                                   while (stack.size() > saved)
                                   {
                                       undo(stack.back());
                                   }
                               },
                               answer);
    assert(next == t_count && stack.empty());
}

void move_only()
{
    using Pointer = std::unique_ptr<int>;
    using Plan = sirkit::SegmentTreeDivideConquer<Pointer>;
    static_assert(!std::is_copy_constructible_v<Plan>);
    Plan plan(4);
    plan.add(0, 4, std::make_unique<int>(11));
    plan.add(1, 3, std::make_unique<int>(5));
    int sum = 1;
    std::vector<int> actual;
    auto add = [scale = std::make_unique<int>(2), &sum](const Pointer &p) { sum += *scale * *p; };
    plan.run_with_rollback([&] { return std::make_unique<int>(sum); }, add,
                           [&](Pointer previous) { sum = *previous; },
                           [&](int) { actual.push_back(sum); });
    assert((actual == std::vector{23, 33, 33, 23}));
    assert(sum == 1);
}

void undo_signature()
{
    Timeline timeline(3);
    timeline.add(0, 3, 7);
    timeline.add(1, 2, 0);
    int sum = 0;
    std::vector<int> undone;
    undone.reserve(2);
    auto undo = [&](int x = -1) noexcept
    {
        undone.push_back(x);
        sum -= x;
    };
    timeline.run([&](int x) { sum += x; }, undo, [&](int) { assert(sum == 7); });
    // 引数を省ける場合も、状態を変えなかった操作を含めて引数付きで取り消す。
    assert((undone == std::vector{0, 7}));
    assert(sum == 0);
}

struct Failure
{
};

struct Copyable
{
    bool fail;
    explicit Copyable(bool error) : fail(error)
    {
    }
    Copyable(const Copyable &other) : fail(other.fail)
    {
        if (fail)
        {
            throw Failure{};
        }
    }
};

void failures()
{
    sirkit::SegmentTreeDivideConquer<Copyable> checked(2);
    checked.add(0, 2, Copyable(false));
    check_error<Failure>([&] { checked.add(0, 2, Copyable(true)); });
    assert(checked.size() == 1);

    Timeline timeline(4);
    timeline.add(0, 4, 1);
    timeline.add(1, 3, 10);
    timeline.add(1, 2, 100);
    int sum = 0;
    check_error<Failure>([&]
                         {
                             timeline.run([&](int x)
                                          {
                                              if (sum > 0)
                                              {
                                                  throw Failure{};
                                              }
                                              sum += x;
                                          },
                                          [&](int x) { sum -= x; },
                                          [](int) {});
                         });
    assert(sum == 0);
    auto fail_at_one = [](int t)
    {
        if (t == 1)
        {
            throw Failure{};
        }
    };
    auto apply = [&](int x) { sum += x; };
    check_error<Failure>([&] { timeline.run(apply, [&](int x) { sum -= x; }, fail_at_one); });
    assert(sum == 0);

    auto save = [&] { return sum; };
    auto restore = [&](int previous) { sum = previous; };
    auto fail_save = [&]
    {
        if (sum != 0)
        {
            throw Failure{};
        }
        return sum;
    };
    auto fail_apply = [&](int x)
    {
        sum += x;
        if (sum > 1)
        {
            throw Failure{};
        }
    };
    check_error<Failure>([&] { timeline.run_with_rollback(fail_save, apply, restore, fail_at_one); });
    assert(sum == 0);
    check_error<Failure>([&] { timeline.run_with_rollback(save, fail_apply, restore, fail_at_one); });
    assert(sum == 0);
    check_error<Failure>([&] { timeline.run_with_rollback(save, apply, restore, fail_at_one); });
    assert(sum == 0);
    assert((sums(timeline) == std::vector{1, 111, 11, 1}));
}

void random_sums(std::mt19937 &rng)
{
    constexpr int n = 100003;
    std::vector<std::int64_t> differences(n + 1);
    Timeline timeline(n);
    for (int i = 0; i < n; ++i)
    {
        int l = static_cast<int>(rng() % (n + 1));
        int r = static_cast<int>(rng() % (n + 1));
        if (l > r)
        {
            std::swap(l, r);
        }
        const int x = static_cast<int>(rng() % 2000000001) - 1000000000;
        timeline.add(l, r, x);
        differences[l] += x;
        differences[r] -= x;
    }
    std::int64_t sum = 0, reference = 0;
    int answers = 0;
    timeline.run([&](int x) { sum += x; },
                 [&](int x) { sum -= x; },
                 [&](int t)
                 {
                     assert(answers++ == t);
                     reference += differences[t];
                     assert(reference == sum);
                 });
    assert(answers == n && sum == 0);
}
}

int main()
{
    boundaries();
    move_only();
    undo_signature();
    failures();
    std::mt19937 rng(363);
    for (int n = 1; n <= 48; ++n)
    {
        inspect_all(n, rng);
    }
    random_sums(rng);
}
