// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_WINDOWED_TOPOLOGICAL_ORDER_DEFINED
#include "../../../Graph/Windowed_Topological_Order.cpp"
#endif
#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using sirkit::Graph;
using sirkit::windowed_topological_order;
using Windows = std::vector<std::pair<int, int>>;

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

bool respects_constraints(const Graph &graph, const Windows &windows, const std::vector<int> &position)
{
    for (std::size_t u = 0; u < graph.size(); ++u)
    {
        const auto [left, right] = windows[u];
        if (position[u] < left || position[u] >= right)
        {
            return false;
        }
        for (const auto v : graph[u])
        {
            if (position[u] >= position[v])
            {
                return false;
            }
        }
    }
    return true;
}

void check(const Graph &graph, const Windows &windows, bool feasible)
{
    const auto answer = windowed_topological_order(graph, windows);
    assert(answer.has_value() == feasible);
    if (answer)
    {
        const auto &[order, position] = *answer;
        assert(order.size() == graph.size() && position.size() == graph.size());
        for (std::size_t v = 0; v < graph.size(); ++v)
        {
            assert(static_cast<std::size_t>(position[v]) < graph.size());
            assert(order[position[v]] == static_cast<int>(v));
        }
        assert(respects_constraints(graph, windows, position));
    }
}

// 頂点ごとの順位を全順列から直接選ぶ。
bool exhaustive(const Graph &graph, const Windows &windows)
{
    std::vector<int> position(graph.size());
    std::iota(position.begin(), position.end(), 0);
    do
    {
        if (respects_constraints(graph, windows, position))
        {
            return true;
        }
    } while (std::next_permutation(position.begin(), position.end()));
    return false;
}

void all_small()
{
    for (int n = 0; n <= 3; ++n)
    {
        Windows intervals;
        for (int left = 0; left <= n; ++left)
        {
            for (int right = left; right <= n; ++right)
            {
                intervals.emplace_back(left, right);
            }
        }
        const int kinds = static_cast<int>(intervals.size());
        int choices = 1;
        for (int v = 0; v < n; ++v)
        {
            choices *= kinds;
        }
        for (int bits = 0; bits < (1 << (n * (n - 1))); ++bits)
        {
            Graph graph(n);
            int index = 0;
            for (int u = 0; u < n; ++u)
            {
                for (int v = 0; v < n; ++v)
                {
                    if (u != v && ((bits >> index++) & 1) != 0)
                    {
                        graph[u].push_back(v);
                    }
                }
            }
            Windows windows(n);
            for (int code = 0; code < choices; ++code)
            {
                int remaining = code;
                for (auto &range : windows)
                {
                    range = intervals[remaining % kinds];
                    remaining /= kinds;
                }
                check(graph, windows, exhaustive(graph, windows));
            }
        }
    }
}

// 既に置いた頂点集合だけを状態にして、置ける次の頂点をすべて試す。
bool by_subsets(const Graph &graph, const Windows &windows)
{
    const int n = static_cast<int>(graph.size());
    std::vector<unsigned> required(n);
    for (int u = 0; u < n; ++u)
    {
        for (const int v : graph[u])
        {
            required[v] |= 1U << u;
        }
    }
    std::vector<std::uint8_t> reachable(1U << n);
    reachable[0] = 1;
    for (unsigned mask = 0; mask < reachable.size(); ++mask)
    {
        if (!reachable[mask])
        {
            continue;
        }
        const int rank = std::popcount(mask);
        for (int v = 0; v < n; ++v)
        {
            const auto [left, right] = windows[v];
            if ((mask & (1U << v)) == 0 && (required[v] & ~mask) == 0 && left <= rank && rank < right)
            {
                reachable[mask | (1U << v)] = 1;
            }
        }
    }
    return reachable.back();
}

void random_instances()
{
    std::mt19937 rng(304);
    for (int test = 0; test < 1200; ++test)
    {
        const int n = 4 + int(rng() % 10);
        Graph graph(n);
        Windows windows(n);
        std::vector<int> order(n);
        std::iota(order.begin(), order.end(), 0);
        std::shuffle(order.begin(), order.end(), rng);
        for (int i = 0; i < n; ++i)
        {
            const int u = order[i];
            const int rank = (test % 3 == 0) ? int(rng() % n) : i;
            const int left = int(rng() % (rank + 1));
            const int right = rank + 1 + int(rng() % (n - rank));
            windows[u] = {left, right};
            for (int j = i + 1; j < n; ++j)
            {
                if (rng() % 5 == 0)
                {
                    graph[u].push_back(order[j]);
                    if (rng() % 9 == 0)
                    {
                        graph[u].push_back(order[j]);
                    }
                }
            }
        }
        if (test % 4 == 0)
        {
            graph[order.back()].push_back(order.front());
        }
        const auto feasible = by_subsets(graph, windows);
        if (n <= 7)
        {
            assert(feasible == exhaustive(graph, windows));
        }
        check(graph, windows, feasible);
    }
}

void boundaries()
{
    check({}, {}, true);
    check({{0}}, {{0, 1}}, false);
    check({{1, 1}, {}}, {{0, 2}, {0, 2}}, true);
    check({{1}, {0}}, {{0, 2}, {0, 2}}, false);
    check(Graph(2), {{0, 1}, {0, 1}}, false);
    check(Graph(2), {{1, 2}, {1, 2}}, false);
    check(Graph(2), {{2, 2}, {0, 2}}, false);
    check({{1}, {}}, {{1, 2}, {0, 2}}, false);
    check({{1}, {}}, {{0, 2}, {0, 1}}, false);
    // 先行頂点への上限の伝播、後続頂点への下限の伝播がそれぞれ必要。
    check({{}, {2}, {}}, {{0, 3}, {0, 3}, {0, 2}}, true);
    check({{}, {0}, {}}, {{0, 3}, {1, 3}, {0, 3}}, true);

    const auto limit = static_cast<std::size_t>(std::numeric_limits<int>::max());
    assert(sirkit::detail::CheckedWindowedOrderSize(limit) == std::numeric_limits<int>::max());
    check_error<std::length_error>([&] { (void)sirkit::detail::CheckedWindowedOrderSize(limit + 1); });
#ifndef SKIP_RUNTIME_CHECKS
    check_error<std::invalid_argument>([] { (void)windowed_topological_order(Graph(1), {}); });
    check_error<std::out_of_range>([] { (void)windowed_topological_order(Graph(1), Windows{{-1, 1}}); });
    check_error<std::out_of_range>([] { (void)windowed_topological_order(Graph(1), Windows{{1, 0}}); });
    check_error<std::out_of_range>([] { (void)windowed_topological_order(Graph(1), Windows{{0, 2}}); });
    check_error<std::out_of_range>([] { (void)windowed_topological_order(Graph{{0}}, Windows{{1, 0}}); });
    check_error<std::out_of_range>([] { (void)windowed_topological_order(Graph(2), Windows{{0, 0}, {-1, 2}}); });
    check_error<std::out_of_range>([] { (void)windowed_topological_order(Graph{{}, {2}}, Windows{{0, 0}, {0, 2}}); });
    check_error<std::out_of_range>([] { (void)windowed_topological_order(Graph{{-1}}, Windows{{0, 1}}); });
    check_error<std::out_of_range>([] { (void)windowed_topological_order(Graph{{1}}, Windows{{0, 1}}); });
#endif
}

void large_instances()
{
    for (const int n : {63, 64, 65, 127, 128, 129, 4095, 4096, 4097})
    {
        const Graph graph(n);
        Windows windows(n, {0, n});
        check(graph, windows, true);
        windows.back().second = n - 1;
        check(graph, windows, true);
        std::fill(windows.begin(), windows.end(), std::pair{1, n});
        check(graph, windows, false);
    }
    // 64順位ずつ離れた位置から埋め、使用済みの区間を左右から併合する。
    Windows blocks;
    for (const int block : {1, 3, 2, 5, 7, 6, 4, 0, 8})
    {
        blocks.insert(blocks.end(), 64, {64 * block, 576});
    }
    check(Graph(blocks.size()), blocks, true);
    blocks.back() = {0, 576};
    check(Graph(blocks.size()), blocks, true);

    constexpr int n = 200000;
    Graph chain(n);
    for (int v = 1; v < n; ++v)
    {
        chain[v].push_back(v - 1);
    }
    Windows windows(n, {0, n});
    check(chain, windows, true);
    windows.front().second = n - 1;
    check(chain, windows, false);
}

} // namespace

int main()
{
    boundaries();
    all_small();
    random_instances();
    large_instances();
}
