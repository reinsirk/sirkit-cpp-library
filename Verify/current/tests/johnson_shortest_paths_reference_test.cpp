// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Johnson_Shortest_Paths.cpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Edge = sirkit::JohnsonEdge;
using Paths = sirkit::JohnsonShortestPaths;
using Distance = std::optional<std::int64_t>;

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

void check(int n, const std::vector<Edge> &edges)
{
    std::vector via(n, std::vector<Distance>(n));
    for (int v = 0; v < n; ++v)
    {
        via[v][v] = 0;
    }
    auto relax = [&](int u, int v, std::int64_t weight)
    {
        if (!via[u][v] || weight < *via[u][v])
        {
            via[u][v] = weight;
        }
    };
    for (const auto &[u, v, weight] : edges)
    {
        relax(u, v, weight);
    }
    for (int k = 0; k < n; ++k)
    {
        for (int u = 0; u < n; ++u)
        {
            for (int v = 0; v < n; ++v)
            {
                if (via[u][k] && via[k][v])
                {
                    relax(u, v, *via[u][k] + *via[k][v]);
                }
            }
        }
    }
    bool has_negative_cycle = false;
    for (int v = 0; v < n; ++v)
    {
        has_negative_cycle = has_negative_cycle || *via[v][v] < 0;
    }
    const Paths paths(n, edges);
    assert(paths.size() == n);
    assert(paths.has_negative_cycle() == has_negative_cycle);
    if (has_negative_cycle)
    {
        check_error<std::domain_error>([&]
                                       {
                                           (void)paths.distances(0);
                                       });
    }
    else
    {
        for (int source = n - 1; source >= 0; --source)
        {
            assert(paths.distances(source) == via[source]);
        }
    }

    int next = 0;
    auto verify_row = [&](int source, std::span<const Distance> distance)
    {
        assert(!has_negative_cycle);
        assert(source == next);
        ++next;
        assert(std::ranges::equal(distance, via[source]));
    };
    const bool ok = sirkit::for_each_johnson_distance_row(n, edges, verify_row);
    assert(ok == !has_negative_cycle);
    assert(next == (ok ? n : 0));
}

void check_components(std::mt19937 &random)
{
    // 各成分は3頂点の閉路。成分間の辺は先の成分にだけ向け、頂点番号と辺順は混ぜる。
    for (int trial = 0; trial < 90; ++trial)
    {
        const int n = 3 * (2 + static_cast<int>(random() % 11));
        std::vector<int> label(n);
        std::iota(label.begin(), label.end(), 0);
        std::shuffle(label.begin(), label.end(), random);
        std::vector<Edge> edges;
        for (int i = 0; i < n; i += 3)
        {
            const int discount = trial % 3 == 0 ? 0 : static_cast<int>(random() % 9);
            edges.push_back({label[i], label[i + 1], -discount});
            edges.push_back({label[i + 1], label[i + 2], 0});
            // 3回に1回は、最後の成分だけに負閉路を作る。
            const bool negative = trial % 3 == 2 && i + 3 == n;
            edges.push_back({label[i + 2], label[i], discount - static_cast<int>(negative)});
            if (i != 0)
            {
                edges.push_back({label[i - 1], label[i], -11});
                for (int j = 0; j < 4; ++j)
                {
                    edges.push_back({label[random() % i], label[i + random() % 3], static_cast<int>(random() % 101) - 50});
                }
            }
        }
        std::shuffle(edges.begin(), edges.end(), random);
        check(n, edges);
    }
}

void check_long_chain()
{
    // 縮約後も長い鎖。重みを上限まで使い、補正後の距離が大きい別の始点も調べる。
    constexpr int n = 16385;
    constexpr auto kWeight = std::numeric_limits<std::int64_t>::max() / 4 / n;
    std::vector<Edge> edges{{n - 1, n - 2, kWeight}};
    for (int i = n - 2; i > 0; --i)
    {
        edges.push_back({i - 1, i, -kWeight});
    }
    const Paths paths(n, edges);
    assert(!paths.has_negative_cycle());
    const auto row = paths.distances(0);
    const auto other = paths.distances(n - 1);
    assert(!row[n - 1] && other[n - 1] == 0 && other[n - 2] == kWeight);
    for (int i = 0; i < n - 1; ++i)
    {
        assert(row[i] == -i * kWeight);
        assert(i == n - 2 || !other[i]);
    }
    assert(paths.distances(0) == row);
}

void check_topological_search()
{
    // 頂点番号の逆順に進む負辺の鎖。先の成分に直接届く辺と孤立点を混ぜる。
    std::vector<Edge> edges{{9, 0, 2}, {8, 0, 3}, {5, 5, 0}, {7, 4, -1}, {6, 2, -7}};
    for (int v = 1; v <= 9; ++v)
    {
        edges.push_back({v, v - 1, -1});
    }
    check(12, edges);
    check(10, edges);
    // 複数の流入辺、同じ成分内での距離の更新、到達不能な成分を含む。
    edges.insert(edges.end(), {{0, 2, 8}, {1, 0, 10}, {8, 2, 10}, {8, 1, 30}, {10, 11, 2}, {11, 10, 1}});
    check(12, edges);
    edges.resize(edges.size() - 2);
    check(10, edges);
    const Paths original(10, edges);
    Paths copy = original;
    Paths moved(std::move(copy));
    Paths assigned(0, {});
    assigned = std::move(moved);
    assert(moved.size() == 0 && copy.size() == 0);
    for (int v = 0; v < original.size(); ++v)
    {
        assert(assigned.distances(v) == original.distances(v));
    }
}

void check_ownership()
{
    Paths paths(3, std::vector<Edge>{{0, 1, -7}, {1, 2, 2}});
    const auto copy = paths;
    Paths cycle(2, std::vector<Edge>{{1, 1, -1}});
    paths = std::move(cycle);
    assert(cycle.size() == 0 && !cycle.has_negative_cycle());
    assert(paths.size() == 2 && paths.has_negative_cycle());
    check_error<std::domain_error>([&]
                                   {
                                       (void)paths.distances(0);
                                   });
    paths = copy;
    const Paths moved(std::move(paths));
    assert(paths.size() == 0 && !paths.has_negative_cycle());
    assert(!moved.has_negative_cycle() && moved.size() == 3);
    assert(moved.distances(0) == std::vector<Distance>({0, -7, -5}));
    assert(copy.distances(1) == std::vector<Distance>({std::nullopt, 0, 2}));
#ifndef SKIP_RUNTIME_CHECKS
    check_error<std::out_of_range>([&]
                                   {
                                       (void)paths.distances(0);
                                   });
    check_error<std::out_of_range>([&]
                                   {
                                       (void)moved.distances(-1);
                                   });
    check_error<std::out_of_range>([&]
                                   {
                                       (void)moved.distances(moved.size());
                                   });
#endif
}
} // namespace

int main()
{
    check(0, {});
    check(1, {{0, 0, -1}});
    check(5, {});
    check(4, {{0, 1, 3}, {0, 2, 1}, {2, 1, 1}, {1, 3, 11}});
    check(5, {{0, 1, 3}, {0, 1, -1}, {2, 3, -10}, {3, 4, 5}, {4, 2, 3}});
    check(5, {{0, 1, 3}, {0, 1, -1}, {2, 3, -10}, {3, 4, 5}, {4, 2, 5}});
    constexpr auto kCap = std::numeric_limits<std::int64_t>::max() / 4 / 4;
    check(4, {{0, 1, -kCap}, {1, 2, -kCap}, {2, 3, -kCap}, {0, 3, kCap}});
    check(3, {{0, 1, -1000000000000}, {1, 2, 1000000000000}, {0, 2, 1}});
    // 到達先が離れている疎なグラフ。後続の成分をすべて走査すると無駄が多い。
    std::vector<Edge> sparse;
    for (int i = 5; i > 0; --i)
    {
        sparse.push_back({i - 1, i, -1});
    }
    for (int i = 32; i < 64; ++i)
    {
        sparse.push_back({i, i - 32, 0});
    }
    check(64, sparse);
    // 大きい強連結成分と孤立点が共存するときは全体を一度に探索する。
    std::vector<Edge> ring{{0, 32, 32}};
    for (int i = 0; i < 32; ++i)
    {
        ring.push_back({i + 1, i, -1});
    }
    check(34, ring);
    check_ownership();
    check_topological_search();
    check_long_chain();
    std::mt19937 random(2173831);
    check_components(random);
    for (int test = 0; test < 800; ++test)
    {
        const int n = static_cast<int>(random() % 9) + 1;
        const int m = static_cast<int>(random() % 31);
        std::vector<int> potentials(n);
        for (int &value : potentials)
        {
            value = static_cast<int>(random() % 31) - 15;
        }
        std::vector<Edge> edges;
        for (int i = 0; i < m; ++i)
        {
            const int u = static_cast<int>(random() % n);
            const int v = static_cast<int>(random() % n);
            const int weight = static_cast<int>(random() % 15) + potentials[v] - potentials[u] - (test % 2 == 0 ? 3 : 0);
            edges.push_back({u, v, weight});
        }
        check(n, edges);
    }
#ifndef SKIP_RUNTIME_CHECKS
    auto ignore = [](int, auto)
    {
    };
    check_error<std::length_error>([&]
                                   {
                                       (void)sirkit::for_each_johnson_distance_row(-1, {}, ignore);
                                   });
    check_error<std::length_error>([]
                                   {
                                       (void)Paths(-1, {});
                                   });
    constexpr auto kBad = std::numeric_limits<std::int64_t>::max() / 8 + 1;
    for (const Edge edge : std::vector<Edge>{{-1, 0, 1}, {2, 0, 1}, {0, -1, 1}, {0, 2, 1}, {0, 1, -kBad}, {0, 1, kBad}})
    {
        check_error<std::out_of_range>([&]
                                       {
                                           (void)Paths(2, std::span(&edge, 1));
                                       });
        check_error<std::out_of_range>(
            [&]
            {
                (void)sirkit::for_each_johnson_distance_row(2, std::span(&edge, 1), ignore);
            });
    }
#endif
}
