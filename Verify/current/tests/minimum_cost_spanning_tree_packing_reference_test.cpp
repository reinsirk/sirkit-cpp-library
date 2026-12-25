// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_MINIMUM_COST_SPANNING_TREE_PACKING_DEFINED
#define SIRKIT_MINIMUM_COST_SPANNING_TREE_PACKING_REFERENCE_SOURCE "../../../Graph/Minimum_Cost_Spanning_Tree_Packing.cpp"
#include SIRKIT_MINIMUM_COST_SPANNING_TREE_PACKING_REFERENCE_SOURCE
#undef SIRKIT_MINIMUM_COST_SPANNING_TREE_PACKING_REFERENCE_SOURCE
#endif

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using Edge = sirkit::SpanningTreePackingEdge;
using Weight = std::int64_t;
using sirkit::minimum_cost_spanning_tree_packing;

template<class Exception, class Operation>
void must_throw(Operation operation)
{
    bool caught = false;
    try
    {
        operation();
    }
    catch (const Exception &)
    {
        caught = true;
    }
    assert(caught);
}

// 小さいグラフでは、n-1 辺で全頂点に到達できる集合を列挙し、互いに素な k 組を全探索する。
std::optional<Weight> brute_force(int n, const std::vector<Edge> &edges, int k)
{
    std::vector<std::pair<unsigned, Weight>> trees;
    for (unsigned mask = 1; mask < (1U << edges.size()); ++mask)
    {
        if (std::popcount(mask) != n - 1) continue;
        unsigned reached = 1;
        Weight cost = 0;
        for (int round = 0; round < n - 1; ++round)
        {
            for (unsigned bits = mask; bits; bits &= bits - 1)
            {
                const auto &[x, y, w] = edges[std::countr_zero(bits)];
                const unsigned pair = (1U << x) | (1U << y);
                if (reached & pair) reached |= pair;
                if (!round) cost += w;
            }
        }
        if (std::popcount(reached) == n) trees.emplace_back(mask, cost);
    }

    std::optional<Weight> best;
    const auto search = [&](auto &self, unsigned used, int remaining, std::size_t next, Weight cost) -> void
    {
        if (remaining == 0)
        {
            if (!best || *best > cost) best = cost;
            return;
        }
        for (auto i = next; i < trees.size(); ++i)
        {
            const auto [mask, w] = trees[i];
            if (!(used & mask)) self(self, used | mask, remaining - 1, i + 1, cost + w);
        }
    };
    search(search, 0, k, 0, 0);
    return best;
}

void check(int n, const std::vector<Edge> &edges, int k, std::optional<Weight> expected)
{
    const auto got = minimum_cost_spanning_tree_packing(n, edges, k);
    assert(got.has_value() == expected.has_value());
    if (!got) return;
    assert(got->cost == *expected);
    assert(got->trees.size() == static_cast<std::size_t>(k));
    std::vector<bool> used(edges.size());
    Weight total = 0;
    for (const auto &tree : got->trees)
    {
        assert(tree.size() == static_cast<std::size_t>(n - 1));
        std::vector<int> parents(n);
        std::iota(parents.begin(), parents.end(), 0);
        const auto root = [&](int v)
        {
            while (v != parents[v])
            {
                parents[v] = parents[parents[v]];
                v = parents[v];
            }
            return v;
        };
        for (const auto id : tree)
        {
            assert(id < edges.size() && !used[id]);
            used[id] = true;
            const auto &[u, v, weight] = edges[id];
            const int a = root(u), b = root(v);
            assert(a != b);
            parents[a] = b;
            total += weight;
        }
    }
    assert(total == *expected);
}

void small_graphs()
{
    // 星が唯一の最小全域木。それを削除すると 0 が孤立するが、全 6 辺を配り直せば 2 本作れる。
    const std::vector<Edge> star{{0, 1, 1}, {0, 2, 1}, {0, 3, 1}, {1, 2, 2}, {2, 3, 2}, {3, 1, 2}};
    check(4, star, 1, 3);
    check(4, star, 2, 9);
    // 0 と 4 の間の 3 本目を棄却してから、縮約した頂点を通る交換で 2 本を完成させる。
    auto contracted = star;
    contracted[1].from = 4;
    contracted.insert(contracted.begin(), 3, {0, 4, -3});
    check(5, contracted, 2, brute_force(5, contracted, 2));

    // K4 の各辺を「なし・負・正」の 3 通りに変える。
    for (int code = 0; code < 729; ++code)
    {
        std::vector<Edge> edges;
        int state = code;
        for (auto [x, y, w] : star)
        {
            if (state % 3) edges.push_back({x, y, state % 3 == 1 ? -w : w});
            state /= 3;
        }
        for (int k = 1; k <= 2; ++k) check(4, edges, k, brute_force(4, edges, k));
    }

    std::mt19937 rng(982451653);
    for (int trial = 0; trial < 2500; ++trial)
    {
        const int n = 2 + static_cast<int>(rng() % 5), k = 1 + static_cast<int>(rng() % 3);
        std::vector<Edge> edges(5 + rng() % 7);
        for (auto &[u, v, weight] : edges)
        {
            u = static_cast<int>(rng() % n);
            v = static_cast<int>(rng() % n);
            weight = static_cast<int>(rng() % 9) - 4;
        }
        check(n, edges, k, brute_force(n, edges, k));
    }
}

void boundary_cases()
{
    check(0, {}, 0, 0);
    check(0, {}, 1, std::nullopt);
    check(1, {{0, 0, -1}}, 3, 0);
    check(2, {{0, 1, 7}}, 0, 0);
    check(2, {{0, 0, 3}, {1, 0, 1}}, 2, std::nullopt);
    check(2, {{0, 1, -1}, {1, 0, -2}, {0, 1, -3}}, 2, -5);
    check(3, {{0, 1, 0}}, std::numeric_limits<int>::max(), std::nullopt);

    constexpr auto low = std::numeric_limits<Weight>::min(), high = std::numeric_limits<Weight>::max();
    check(2, {{0, 1, low}}, 1, low);
    check(2, {{0, 1, high}}, 1, high);
    check(3, {{0, 1, high}, {1, 0, high}, {0, 1, low}, {0, 1, low}}, 2, std::nullopt);
    // 挿入順に足せばあふれる。最終結果だけで範囲を判定する。
    const std::vector<Edge> cancel{{0, 1, low}, {0, 1, low}, {0, 1, high}, {0, 1, high}};
    const auto pack = minimum_cost_spanning_tree_packing(2, cancel, 4);
    assert(pack && pack->cost == -2);
    for (const Weight w : {low, high})
    {
        const std::vector<Edge> edges{{0, 1, w}, {0, 1, w}};
        must_throw<std::overflow_error>([&] { minimum_cost_spanning_tree_packing(2, edges, 2); });
    }
#ifndef SKIP_RUNTIME_CHECKS
    must_throw<std::invalid_argument>([] { minimum_cost_spanning_tree_packing(-1, {}, 0); });
    must_throw<std::invalid_argument>([] { minimum_cost_spanning_tree_packing(0, {}, -1); });
    for (const auto &edge : std::vector<Edge>{{-1, 1, 0}, {2, 0, 0}, {1, -1, 0}, {0, 2, 0}})
    {
        must_throw<std::out_of_range>([&] { minimum_cost_spanning_tree_packing(2, {&edge, 1}, 1); });
    }
#endif
}

void large_graphs()
{
    // 同じ道を 3 回入れ、最後の頂点への辺は 2 本。辺数が十分でも橋に相当するカットで失敗する。
    constexpr int n = 50000, k = 3;
    std::vector<Edge> path;
    for (int j = 0; j < k; ++j)
    {
        for (int i = 1; i < n - 1; ++i) path.push_back({i - 1, i, 0});
    }
    for (int i = n - 2; i > 0; --i) path.push_back({0, i, 1});
    for (int j = 0; j < k - 1; ++j) path.push_back({n - 2, n - 1, 2});
    check(n, path, k, std::nullopt);
    path.push_back({n - 1, 0, 3});
    check(n, path, k, 7);

    // 5 本のランダムな木を混ぜる。全辺を使う必要があるので、費用は分割方法によらない。
    std::mt19937 rng(15485863);
    std::vector<Edge> trees;
    Weight sum = 0;
    for (int j = 0; j < 5; ++j)
    {
        for (int i = 1; i < 500; ++i)
        {
            const int w = static_cast<int>(rng() % 100) - 50;
            trees.push_back({i, static_cast<int>(rng() % i), w});
            sum += w;
        }
    }
    std::shuffle(trees.begin(), trees.end(), rng);
    check(500, trees, 5, sum);
}
} // namespace

int main()
{
    small_graphs();
    boundary_cases();
    large_graphs();
}
