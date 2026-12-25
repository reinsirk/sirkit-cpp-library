// SPDX-License-Identifier: CC0-1.0
#include "../Algorithm/Mo.cpp"
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <utility>
#include <vector>

using namespace sirkit;

void print(const auto &values)
{
    for (const auto value : values)
    {
        std::cout << value << ' ';
    }
    std::cout << '\n';
}

void static_ranges()
{
    const std::vector<std::int64_t> a{2, 7, 1, 8, 2};
    Mo mo(5);
    mo.add_query(1, 4);
    mo.add_query(0, 5);
    mo.add_query(2, 2);
    mo.add_query(1, 4);
    print(mo.order());

    std::int64_t sum = 0;
    std::vector<std::int64_t> answers(mo.query_count());
    const auto add = [&](std::int32_t i) { sum += a[static_cast<std::size_t>(i)]; };
    const auto erase = [&](std::int32_t i) { sum -= a[static_cast<std::size_t>(i)]; };
    const auto window = mo.run(add, erase, [&](std::size_t id) { answers[id] = sum; });
    print(answers); // 16 20 0 16
    std::cout << window.left << ' ' << window.right << ' ' << mo.block_size() << '\n';

    // 最大値は要素を削除しにくいので、追加と保存・復元だけで求める。
    std::int64_t best = 0, saved = 0;
    std::vector<std::int64_t> maxima(mo.query_count());
    mo.run_rollback([&](std::int32_t i) { best = std::max(best, a[static_cast<std::size_t>(i)]); },
                    [&] { saved = best; }, [&] { best = saved; }, [&] { best = 0; },
                    [&](std::size_t id) { maxima[id] = best; });
    print(maxima); // 8 8 0 8
}

void ranges_with_updates()
{
    struct Change
    {
        std::int32_t position;
        std::int64_t before, after;
    };
    std::vector<std::int64_t> values{1, 2, 3, 4};
    const std::vector<Change> changes{{1, 2, 5}, {3, 4, 0}};
    MoWithUpdates timed(4);
    timed.reserve_queries(5);
    timed.reserve_updates(2);
    timed.add_query(0, 4);
    timed.add_update(changes[0].position);
    timed.add_query(1, 3);
    timed.add_update(changes[1].position);
    timed.add_query(0, 4);
    timed.add_query(0, 4, 0);
    timed.add_query(3, 3);

    std::int64_t sum = 0;
    std::vector<std::int64_t> answers(timed.query_count());
    const auto insert = [&](std::int32_t i) { sum += values[static_cast<std::size_t>(i)]; };
    const auto remove = [&](std::int32_t i) { sum -= values[static_cast<std::size_t>(i)]; };
    const auto assign = [&](std::size_t id, std::int32_t l, std::int32_t r, bool forward)
    {
        const auto c = changes[id];
        const bool active = l <= c.position && c.position < r;
        if (active)
        {
            remove(c.position);
        }
        values[static_cast<std::size_t>(c.position)] = forward ? c.after : c.before;
        if (active)
        {
            insert(c.position);
        }
    };
    const auto apply = [&](std::size_t id, std::int32_t l, std::int32_t r) { assign(id, l, r, true); };
    const auto undo = [&](std::size_t id, std::int32_t l, std::int32_t r) { assign(id, l, r, false); };
    const auto state = timed.run(insert, remove, apply, undo, [&](std::size_t id) { answers[id] = sum; });
    print(answers); // 10 8 9 10 0
    std::cout << state.left << ' ' << state.right << ' ' << state.time << '\n';

    for (auto i = state.left; i < state.right; ++i)
    {
        remove(i);
    }
    for (auto t = state.time; t; --t)
    {
        undo(t - 1, state.left, state.left);
    }
    std::cout << values[1] << ' ' << values[3] << '\n';
    std::cout << timed.queries().size() << ' ' << timed.updates().size() << ' ' << timed.update_position(0) << '\n';
    auto copy = timed;
    copy.clear_requests();
    auto moved = std::move(copy);
    std::cout << copy.length() << ' ' << copy.empty() << ' ' << moved.length() << ' ' << moved.empty() << '\n';
    copy.reset(1);
    copy.add_update(0);
    copy.add_query(0, 1);
    copy.clear();
}

void rectangles()
{
    const int grid[2][3] = {{1, 2, 1}, {2, 3, 3}};
    Mo2D mo(2, 3);
    mo.add_query(0, 0, 2, 2);
    mo.add_query(1, 1, 2, 3);
    mo.add_query(0, 1, 0, 3);

    const auto order = mo.order();
    std::vector<std::size_t> visited;
    std::vector<int> answers(mo.query_count());
    int frequency[4]{}, distinct = 0;
    const auto add = [&](int row, int col)
    {
        if (++frequency[grid[row][col]] == 1)
        {
            ++distinct;
        }
    };
    const auto erase = [&](int row, int col)
    {
        if (--frequency[grid[row][col]] == 0)
        {
            --distinct;
        }
    };
    mo.run(add, erase, [&](std::size_t id)
           {
               visited.push_back(id);
               answers[id] = distinct;
           });
    assert(visited == order);
    assert((answers == std::vector<int>{3, 1, 0}));
}

int main()
{
    static_ranges();
    ranges_with_updates();
    rectangles();
}
