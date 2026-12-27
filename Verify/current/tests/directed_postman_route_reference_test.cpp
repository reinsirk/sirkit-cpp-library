// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Directed_Postman_Route.cpp"
#include "../../../Graph/Min_Cost_Flow.cpp"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <optional>
#include <queue>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Edge = sirkit::DirectedPostmanEdge;
using Edges = std::vector<Edge>;
using Cost = std::int64_t;
using sirkit::minimum_directed_postman_plan;
using sirkit::minimum_directed_postman_route;

// 既に通った辺をビット集合にしたグラフ上で、全終点の最小費用を独立に求める。
std::vector<Cost> by_edge_mask(int n, const Edges &edges, int start)
{
    const int states = (1 << edges.size()) * n;
    std::vector<Cost> d(states, -1);
    using Entry = std::pair<Cost, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
    d[start] = 0;
    queue.emplace(0, start);
    while (!queue.empty())
    {
        const auto [cost, state] = queue.top();
        queue.pop();
        if (d[state] != cost)
        {
            continue;
        }
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            const auto [u, v, weight] = edges[i];
            if (state % n == u)
            {
                const auto next = (state / n | (1 << i)) * n + v;
                if (d[next] == -1 || d[next] > cost + weight)
                {
                    d[next] = cost + weight;
                    queue.emplace(d[next], next);
                }
            }
        }
    }
    return {d.end() - n, d.end()};
}

void check(int n, const Edges &edges, int start, int finish, Cost answer)
{
    const auto plan = minimum_directed_postman_plan(n, edges, start, finish);
    const auto route = minimum_directed_postman_route(n, edges, start, finish);
    assert(plan.has_value() == (answer != -1));
    assert(route.has_value() == plan.has_value());
    if (!plan)
    {
        return;
    }
    assert(plan->cost == answer && route->cost == answer);
    assert(route->vertices.size() == route->edge_ids.size() + 1);
    assert(route->vertices.front() == start && route->vertices.back() == plan->finish);
    assert(finish == -1 || route->vertices.back() == finish);
    std::vector<int> counts(edges.size());
    Cost sum = 0;
    for (std::size_t i = 0; i < route->edge_ids.size(); ++i)
    {
        const int id = route->edge_ids[i];
        assert(0 <= id && id < static_cast<int>(edges.size()));
        ++counts[id];
        assert(route->vertices[i] == edges[id].from && route->vertices[i + 1] == edges[id].to);
        sum += edges[id].weight;
    }
    assert(sum == answer && counts == plan->traversals);
    assert(std::find(counts.begin(), counts.end(), 0) == counts.end());
}

void compare(int n, const Edges &edges)
{
    for (int s = 0; s < n; ++s)
    {
        const auto answers = by_edge_mask(n, edges, s);
        Cost best = -1;
        for (int t = 0; t < n; ++t)
        {
            check(n, edges, s, t, answers[t]);
            if (answers[t] >= 0 && (best < 0 || answers[t] < best))
            {
                best = answers[t];
            }
        }
        check(n, edges, s, -1, best);
    }
}

template <class Error, class Fn> void rejects(Fn call)
{
    try
    {
        call();
    }
    catch (const Error &)
    {
        return;
    }
    assert(false);
}

void bounds()
{
    constexpr int limit = std::numeric_limits<int>::max();
    using sirkit::detail::check_directed_postman_size;
    check_directed_postman_size(limit - 2, limit - 2);
    rejects<std::invalid_argument>([] { (void)minimum_directed_postman_plan(0, {}); });
    rejects<std::length_error>([] { check_directed_postman_size(limit - 1, 0); });
    rejects<std::length_error>([] { check_directed_postman_size(1, limit - 1); });
    const std::vector<int> counts{2, 1};
    assert(sirkit::detail::directed_postman_length(counts, 3) == 3);
    rejects<std::length_error>([&] { (void)sirkit::detail::directed_postman_length(counts, 2); });
#ifndef SKIP_RUNTIME_CHECKS
    rejects<std::out_of_range>([] { (void)minimum_directed_postman_plan(2, {}, -1); });
    rejects<std::out_of_range>([] { (void)minimum_directed_postman_route(2, {}, 1, 2); });
    rejects<std::out_of_range>([] { (void)minimum_directed_postman_plan(1, Edges{{0, -1, 0}}); });
    rejects<std::out_of_range>([] { (void)minimum_directed_postman_plan(1, Edges{{1, 0, 0}}); });
    rejects<std::invalid_argument>([] { (void)minimum_directed_postman_plan(1, Edges{{0, 0, -1}}); });
#endif
    constexpr Cost max = std::numeric_limits<Cost>::max();
    check(1, {{0, 0, max}}, 0, -1, max);
    rejects<std::overflow_error>([] { (void)minimum_directed_postman_plan(1, Edges{{0, 0, max}, {0, 0, 1}}); });
    const Edges need_extra{{0, 1, 0}, {0, 1, 0}, {1, 0, max / 2 + 1}};
    check(2, need_extra, 0, -1, max / 2 + 1);
    rejects<std::overflow_error>([&] { (void)minimum_directed_postman_route(2, need_extra, 0, 0); });
    // 戻れない頂点2の判定より先に、1から0への追加費用が上限を超える。
    const Edges stranded{{0, 1, 0}, {0, 1, 0}, {0, 1, 0}, {1, 0, max / 2 + 1}, {0, 2, 0}};
    rejects<std::overflow_error>([&] { (void)minimum_directed_postman_plan(3, stranded, 0, 0); });
    // 供給点が一つでも、到達可能な需要点2への費用が先に上限を超え得る。
    Edges unreachable{{0, 1, 0}, {0, 1, 0}, {1, 2, max / 2 + 1}, {2, 1, 0}, {2, 1, 0}};
    rejects<std::overflow_error>([&] { (void)minimum_directed_postman_plan(3, unreachable, 0, 1); });
    unreachable[2].weight = max / 2;
    assert(!minimum_directed_postman_plan(3, unreachable, 0, 1));
}
} // namespace

int main()
{
    bounds();
    compare(3, {});
    // 次数の調整が不要な開いた歩道、未訪問の自己辺、平行辺を含む閉路。
    compare(4, {{0, 1, 2}, {1, 2, 3}, {2, 0, 4}, {0, 3, 0}});
    compare(4, {{0, 1, 2}, {1, 2, 3}, {3, 3, 0}});
    compare(4, {{0, 1, 2}, {0, 1, 0}, {1, 0, 3}, {1, 2, 1}, {2, 2, 0}, {2, 0, 4}});
    // 供給点が複数で需要点は一つ。終点自由なら最も高い帰路を省ける。
    compare(4, {{0, 1, 0}, {0, 1, 1}, {1, 0, 4}, {0, 2, 1}, {0, 2, 1}, {2, 0, 8}});
    // 逆向きの最短路木で同距離と更新前の候補が混ざる。頂点3は始点から到達できない。
    compare(4, {{0, 1, 0}, {0, 1, 0}, {0, 2, 1}, {0, 2, 1}, {1, 0, 9}, {2, 0, 1},
                {1, 2, 0}, {2, 1, 0}});
    compare(4, {{0, 1, 1}, {0, 1, 1}, {0, 2, 1}, {2, 0, 1}, {0, 3, 0}});
    compare(4, {{0, 1, 2}, {1, 0, 1}, {2, 3, 0}, {3, 2, 0}});
    compare(3, {{0, 1, 1}, {0, 2, 1}});
    compare(3, {{0, 1, 0}, {0, 1, 0}, {0, 2, 0}, {0, 2, 0}, {1, 0, 10}, {2, 0, 1}});
    compare(3, {{0, 1, 4}, {1, 2, 0}, {1, 2, 2}, {1, 2, 0}, {2, 1, 3}, {2, 2, 0}});
    // 3頂点の全単純有向グラフ。自己辺も含め、辺によって費用を変える。
    for (int mask = 0; mask < 512; ++mask)
    {
        Edges edges;
        for (int i = 0; i < 9; ++i)
        {
            if (mask >> i & 1)
            {
                edges.push_back({i / 3, i % 3, (i * 7 + mask) % 4});
            }
        }
        compare(3, edges);
    }
    std::mt19937 rng(486);
    for (int test = 0; test < 850; ++test)
    {
        const int n = 1 + static_cast<int>(rng() % 6);
        Edges edges(rng() % 10);
        for (auto &e : edges)
        {
            e = {static_cast<int>(rng() % n), static_cast<int>(rng() % n), static_cast<Cost>(rng() % 12)};
        }
        compare(n, edges);
    }
    // 道を展開すると25億辺を超える。通過回数だけなら線形領域で足りる。
    constexpr int n = 50000;
    Edges edges;
    for (int v = 1; v < n; ++v)
    {
        edges.push_back({v - 1, v, 1});
    }
    check(n, edges, 0, -1, n - 1);
    edges.insert(edges.end(), n + 1, {n - 1, 0, 1});
    const auto plan = minimum_directed_postman_plan(n, edges, 0, 0);
    assert(plan && plan->cost == Cost{n} * (n + 1));
    assert(plan->traversals[0] == n + 1 && plan->traversals.back() == 1);
}
