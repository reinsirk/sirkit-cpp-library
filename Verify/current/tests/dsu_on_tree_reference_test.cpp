// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/DSU_On_Tree.cpp"

#include <algorithm>
#include <cassert>
#include <bit>
#include <cstddef>
#include <limits>
#include <memory>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
void check_walk(const sirkit::DsuOnTree &tree, const std::vector<std::vector<bool>> &expected,
                int leaves, std::size_t expected_adds)
{
    const int n = static_cast<int>(expected.size());
    assert(tree.size() == n);
    for (bool reset_all : {false, true, true, false})
    {
        std::vector<bool> live(n);
        std::vector<int> answers(n), additions(n);
        auto add = [&, token = std::make_unique<int>()](int v)
        {
            assert(!live[v]);
            live[v] = true;
            ++additions[v];
        };
        auto answer = [&, token = std::make_unique<int>()](int v)
        {
            assert(live == expected[v]);
            ++answers[v];
        };
        if (reset_all)
        {
            int resets = 0;
            auto reset = [&, token = std::make_unique<int>()]
            {
                assert(std::any_of(live.begin(), live.end(), [](bool bit) { return bit; }));
                std::fill(live.begin(), live.end(), false);
                ++resets;
            };
            tree.run_with_reset(std::move(add), std::move(reset), std::move(answer));
            assert(resets == leaves);
        }
        else
        {
            tree.run(std::move(add), [&](int v)
            {
                assert(live[v]);
                live[v] = false;
            }, std::move(answer));
        }
        assert(std::none_of(live.begin(), live.end(), [](bool bit) { return bit; }));
        assert(std::all_of(answers.begin(), answers.end(), [](int count) { return count == 1; }));
        assert(std::accumulate(additions.begin(), additions.end(), std::size_t{0}) == expected_adds);
        for (int count : additions)
        {
            assert(count >= 1 && count <= std::bit_width(static_cast<unsigned>(n)));
        }
    }
}

void check(const std::vector<int> &parents)
{
    const int n = static_cast<int>(parents.size());
    std::vector<std::vector<bool>> expected(n, std::vector<bool>(n));
    std::vector<bool> leaf(n, true);
    for (int child = 0; child < n; ++child)
    {
        if (parents[child] != -1)
        {
            leaf[parents[child]] = false;
        }
        for (int v = child; v != -1; v = parents[v])
        {
            expected[v][child] = true;
        }
    }
    const int leaves = static_cast<int>(std::count(leaf.begin(), leaf.end(), true));
    // 頂点ごとに自身と軽い子の部分木を追加する。子孫表から総数を直接数える。
    std::vector<std::size_t> largest(n);
    std::size_t expected_adds = 0;
    for (int v = 0; v < n; ++v)
    {
        const auto count = static_cast<std::size_t>(std::count(expected[v].begin(), expected[v].end(), true));
        expected_adds += count;
        const int p = parents[v];
        if (p != -1)
        {
            largest[p] = std::max(largest[p], count);
        }
    }
    expected_adds -= std::accumulate(largest.begin(), largest.end(), std::size_t{0});
    check_walk(sirkit::DsuOnTree(parents), expected, leaves, expected_adds);
    const sirkit::SubtreeIntervals intervals(parents);
    check_walk(sirkit::DsuOnTree(intervals), expected, leaves, expected_adds);
    for (int v = 0; v < n; ++v)
    {
        assert(intervals.vertex_at(intervals.index(v)) == v);
        for (int u = 0; u < n; ++u)
        {
            assert(intervals.contains(v, u) == expected[v][u]);
        }
    }
}

template <typename Error, typename Action>
void check_error(Action action)
{
    bool caught = false;
    try
    {
        action();
    }
    catch (const Error &)
    {
        caught = true;
    }
    assert(caught);
}
} // namespace

int main()
{
    check({});
    check({-1});
    check({-1, -1, -1, -1});
    check({-1, -1, 0, -1, 2, 1, 3, 1, 5, 3, 4, 4});
    check({-1, 0, 0, 0, 1, 2, 1, 3, 2, 1, 2, 2, 1, 1});
    check({3, 3, 4, -1, 0, 2, -1, 3, 7});
    check({-1, 0, 0, 0, 3, 3, 4, 2, 1});
    check({2, 2, -1, -1, 3, -1});

    // 直下の部分木の大きさが1,2,3,4と増え、重い子の候補が順に交代する。
    check({-1, 0, 0, 0, 0, 2, 3, 3, 4, 4, 4, -1, 11});
    // 直下の子の大きさが1,3,2,3のときも最大の区間を1回だけ使う。
    check({-1, 0, 0, 0, 0, 2, 2, 3, 4, 4});
    // 多数の軽い子が待つ間に、重い子の下でも軽い子を積む。
    std::vector<int> wide(257, 0);
    wide[0] = -1;
    std::fill(wide.begin() + 129, wide.end(), 1);
    check(wide);

    std::mt19937 random(9131179);
    for (int test = 0; test < 950; ++test)
    {
        const int n = 1 + static_cast<int>(random() % 65);
        std::vector<int> parents(n, -1), ordered(n, -1), order(n);
        std::iota(order.begin(), order.end(), 0);
        std::shuffle(order.begin(), order.end(), random);
        for (int i = 1; i < n; ++i)
        {
            if (random() % 6)
            {
                ordered[i] = static_cast<int>(random() % i);
                parents[order[i]] = order[ordered[i]];
            }
        }
        check(ordered);
        check(parents);
    }

    constexpr int kLength = 190000;
    std::vector<int> parents(kLength);
    std::iota(parents.begin(), parents.end(), -1);
    const sirkit::DsuOnTree chain(parents);
    int active = 0;
    std::size_t adds = 0, removes = 0;
    chain.run(
        [&](int) { ++active; ++adds; },
        [&](int) { --active; ++removes; },
        [&](int v) { assert(active == kLength - v); });
    assert(adds == kLength && removes == kLength && active == 0);
    int resets = 0;
    chain.run_with_reset(
        [&](int) { ++active; },
        [&] { active = 0; ++resets; },
        [&](int v) { assert(active == kLength - v); });
    assert(resets == 1 && active == 0);

    constexpr int kBalanced = (1 << 14) - 1;
    parents.resize(kBalanced);
    for (int v = 1; v < kBalanced; ++v)
    {
        parents[v] = (v - 1) / 2;
    }
    const sirkit::DsuOnTree balanced(parents);
    adds = 0;
    removes = 0;
    balanced.run(
        [&](int) { ++active; ++adds; },
        [&](int) { --active; ++removes; },
        [&](int v)
        {
            const int level = static_cast<int>(std::bit_width(static_cast<unsigned>(v + 1)));
            assert(active == (1 << (15 - level)) - 1);
        });
    assert(adds == removes && adds <= 14 * kBalanced && active == 0);

    sirkit::SubtreeIntervals moved(std::vector<int>{-1, 0});
    const auto intervals = std::move(moved);
    assert(moved.order().empty());
    assert(intervals.size() == 2);
#ifndef SKIP_RUNTIME_CHECKS
    check_error<std::out_of_range>([&] { (void)intervals.index(-1); });
    check_error<std::out_of_range>([&] { (void)intervals.vertex_at(2); });
#endif
    check_error<std::length_error>([]
    {
        sirkit::detail::checked_subtree_interval_size(std::numeric_limits<std::size_t>::max());
    });
    check_error<std::out_of_range>([] { const sirkit::DsuOnTree bad(std::vector<int>{-1, -2}); });
    check_error<std::out_of_range>([] { const sirkit::DsuOnTree bad(std::vector<int>{-1, 3}); });
    check_error<std::invalid_argument>([] { const sirkit::DsuOnTree bad(std::vector<int>{1, 0}); });
    check_error<std::invalid_argument>([] { const sirkit::DsuOnTree bad(std::vector<int>{-1, 0, 2}); });
}
