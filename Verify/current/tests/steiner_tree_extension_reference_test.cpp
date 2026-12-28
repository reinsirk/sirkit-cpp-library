// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Steiner_Tree_Extension.cpp"
#include "../../../Graph/Steiner_Tree.cpp"

#include <algorithm>
#include <array>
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
using Edge = sirkit::SteinerTreeEdge;
using Extension = sirkit::SteinerTreeExtension;
using Pair = std::pair<int, int>;
using Value = std::uint64_t;
using Answer = std::optional<std::int64_t>;
constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
constexpr Value kOverflow = static_cast<Value>(kMax) + 1;
constexpr Value kDisconnected = std::numeric_limits<Value>::max();

template <typename Exception, typename Action>
void expect_error(Action action)
{
    try
    {
        action();
        assert(false);
    }
    catch (const Exception &)
    {
    }
}

// 辺の選び方をすべて試す。各連結成分の費用から、その部分集合を結ぶ費用を得る。
std::vector<Value> enumerate(int n, const std::vector<Edge> &edges)
{
    std::vector<Value> best(1 << n, kDisconnected);
    best[0] = 0;
    std::vector<int> labels(n), masks(n);
    for (unsigned selected = 0; selected < (1U << edges.size()); ++selected)
    {
        std::iota(labels.begin(), labels.end(), 0);
        Value sum = 0;
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            if ((selected >> i) & 1U)
            {
                const auto [u, v, weight] = edges[i];
                const int before = labels[u], after = labels[v];
                std::replace(labels.begin(), labels.end(), before, after);
                sum = std::min(kOverflow, sum + static_cast<Value>(weight));
            }
        }
        std::fill(masks.begin(), masks.end(), 0);
        for (int v = 0; v < n; ++v)
        {
            masks[labels[v]] |= 1 << v;
        }
        for (int mask : masks)
        {
            best[mask] = std::min(best[mask], sum);
        }
    }
    for (int v = 0; v < n; ++v)
    {
        for (int mask = 0; mask < (1 << n); ++mask)
        {
            best[mask] = std::min(best[mask], best[mask | (1 << v)]);
        }
    }
    return best;
}

Answer decode(Value value)
{
    if (value == kDisconnected)
    {
        return std::nullopt;
    }
    assert(value < kOverflow);
    return static_cast<std::int64_t>(value);
}

void check(int n, const std::vector<Edge> &edges, const std::vector<int> &fixed, const std::vector<Value> &best)
{
    int mask = 0;
    for (int v : fixed)
    {
        mask |= 1 << v;
    }
    const Extension extension(n, edges, fixed);
    assert(extension.size() == n);
    assert(extension.pair_costs({}).empty());
    std::vector<Answer> single, answers;
    std::vector<Pair> pairs;
    for (int v = 0; v < n; ++v)
    {
        const auto expected = best[mask | (1 << v)];
        if (expected == kOverflow)
        {
            expect_error<std::overflow_error>([&] { (void)extension.cost(v); });
        }
        else
        {
            single.push_back(decode(expected));
            assert(extension.cost(v) == single.back());
        }
        for (int u = 0; u < n; ++u)
        {
            const auto both = best[mask | (1 << u) | (1 << v)];
            if (both == kOverflow)
            {
                const std::array<Pair, 1> request{{{u, v}}};
                expect_error<std::overflow_error>([&] { (void)extension.pair_costs(request); });
            }
            else
            {
                pairs.emplace_back(u, v);
                answers.push_back(decode(both));
            }
        }
    }
    if (single.size() == static_cast<std::size_t>(n))
    {
        assert(extension.costs() == single);
    }
    else
    {
        expect_error<std::overflow_error>([&] { (void)extension.costs(); });
    }
    assert(extension.pair_costs(pairs) == answers);
    std::reverse(pairs.begin(), pairs.end());
    std::reverse(answers.begin(), answers.end());
    assert(extension.pair_costs(pairs) == answers);
}

void check_small_graphs()
{
    check(0, {}, {}, {0});
    // 4頂点の全ての辺を「辺なし、費用0、費用3」から選び、全固定集合を調べる。
    for (int code = 0; code < 729; ++code)
    {
        std::vector<Edge> edges;
        int rest = code;
        for (int v = 1; v < 4; ++v)
        {
            for (int u = 0; u < v; ++u)
            {
                if (rest % 3)
                {
                    edges.push_back({u, v, rest % 3 == 1 ? 0 : 3});
                }
                rest /= 3;
            }
        }
        const auto best = enumerate(4, edges);
        for (int mask = 0; mask < 16; ++mask)
        {
            std::vector<int> fixed;
            for (int v = 0; v < 4; ++v)
            {
                if (mask & (1 << v))
                {
                    fixed.push_back(v);
                }
            }
            check(4, edges, fixed, best);
        }
    }

    std::mt19937 random(395364);
    for (int trial = 0; trial < 1400; ++trial)
    {
        const int n = 1 + static_cast<int>(random() % 7);
        std::vector<Edge> edges(random() % 12);
        for (auto &[u, v, weight] : edges)
        {
            u = static_cast<int>(random() % n);
            v = static_cast<int>(random() % n);
            weight = random() % 17;
            if (trial % 4 == 0 && random() % 2)
            {
                weight = kMax - weight;
            }
        }
        std::vector<int> fixed(random() % (n + 3));
        for (int &v : fixed)
        {
            v = static_cast<int>(random() % n);
        }
        check(n, edges, fixed, enumerate(n, edges));
    }
}

void check_limits()
{
    const std::vector<Edge> edges{{0, 1, 1}, {1, 2, kMax - 1}, {2, 3, 1}, {4, 4, kMax}};
    const Extension extension(5, edges, std::array{0, 0, 2});
    assert(extension.cost(1) == kMax);
    assert(!extension.cost(4));
    expect_error<std::overflow_error>([&] { (void)extension.cost(3); });
    expect_error<std::overflow_error>([&] { (void)extension.costs(); });
    const std::array<Pair, 3> mixed{{{0, 1}, {3, 4}, {1, 3}}};
    expect_error<std::overflow_error>([&] { (void)extension.pair_costs(mixed); });
    const std::array<Pair, 3> safe{{{0, 1}, {3, 4}, {4, 3}}};
    assert((extension.pair_costs(safe) == std::vector<Answer>{kMax, {}, {}}));

    const Extension disconnected(5, edges, std::array{0, 3, 4});
    assert(disconnected.costs() == std::vector<Answer>(5));
    assert(disconnected.pair_costs(mixed) == std::vector<Answer>(3));
    const Extension empty(5, edges, {});
    assert(empty.costs() == std::vector<Answer>(5, 0));
    assert((empty.pair_costs(safe) == std::vector<Answer>{1, {}, {}}));
    expect_error<std::overflow_error>([&] { (void)empty.pair_costs(std::array<Pair, 1>{{{0, 3}}}); });

    expect_error<std::length_error>([] { (void)Extension(-1, {}, {}); });
    constexpr int kBits = std::numeric_limits<std::size_t>::digits;
    std::vector<int> many(kBits);
    std::iota(many.begin(), many.end(), 0);
    expect_error<std::length_error>([&] { (void)Extension(kBits, {}, many); });
    many.pop_back();
    expect_error<std::length_error>([&] { (void)Extension(kBits, {}, many); });
#ifndef SKIP_RUNTIME_CHECKS
    for (int invalid : {-1, 5})
    {
        expect_error<std::out_of_range>([&] { (void)Extension(5, edges, std::array{invalid}); });
        expect_error<std::out_of_range>([&] { (void)Extension(5, std::array{Edge{invalid, 3, 0}}, {}); });
        expect_error<std::out_of_range>([&] { (void)Extension(5, std::array{Edge{3, invalid, 0}}, {}); });
        expect_error<std::out_of_range>([&] { (void)extension.cost(invalid); });
        expect_error<std::out_of_range>([&] { (void)extension.pair_costs(std::array<Pair, 1>{{{invalid, 0}}}); });
        expect_error<std::out_of_range>([&] { (void)extension.pair_costs(std::array<Pair, 1>{{{0, invalid}}}); });
    }
    expect_error<std::invalid_argument>([] { (void)Extension(1, std::array{Edge{0, 0, -1}}, {}); });
    // 既存の関数は結ぶ頂点が1個だけなら辺を調べずに返す。
    assert(sirkit::minimum_steiner_tree(1, std::array{Edge{0, 0, -1}}, std::array{0})->cost == 0);
#endif
}

void check_storage()
{
    const Extension extension = []
    {
        std::vector<Edge> edges{{0, 1, 4}, {0, 1, 2}, {1, 2, 1}, {1, 3, 3}, {3, 4, 5}, {3, 5, 7}};
        std::vector<int> fixed{2, 0, 2};
        Extension owned(6, edges, fixed);
        edges.clear();
        fixed.clear();
        return owned;
    }();
    auto copy = extension;
    const Extension moved(std::move(copy));
    const std::array<Pair, 5> pairs{{{1, 4}, {3, 4}, {5, 4}, {5, 4}, {4, 5}}};
    const std::vector<Answer> expected{11, 11, 18, 18, 18};
    assert(extension.pair_costs(pairs) == expected);
    assert(moved.pair_costs(pairs) == expected);
    assert(extension.costs() == moved.costs());
}

void check_paths()
{
    // 固定する両端点をパスの端に寄せる。頂点番号順では一周で緩和が終わらない。
    constexpr int n = 401;
    std::mt19937 random(20261227);
    std::vector<int> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::shuffle(order.begin(), order.end(), random);
    std::vector<Edge> edges;
    for (int i = 1; i < n; ++i)
    {
        edges.push_back({order[i - 1], order[i], 1});
    }
    const Extension path(n, edges, std::array{order[0], order[1]});
    const auto all = path.costs();
    std::vector<Pair> requests;
    std::vector<Answer> expected;
    for (int i = 0; i < n; ++i)
    {
        assert(all[order[i]] == std::max(1, i));
        requests.emplace_back(order[i], order[64]);
        expected.emplace_back(std::max(i, 64));
    }
    assert(path.pair_costs(requests) == expected);
}

void check_density()
{
    std::mt19937 random(364395);
    for (const int n : {15, 16, 17, 31, 32, 33})
    {
        // 表の行数と幅の大小、距離表を作る辺数の直前と直後を変える。
        std::vector<int> fixed(n <= 16 ? 4 : 5);
        std::iota(fixed.begin(), fixed.end(), 0);
        std::vector<Edge> edges;
        for (int i = 1; i < n; ++i)
        {
            edges.push_back({i - 1, i, i + 3});
        }
        while (static_cast<int>(edges.size()) + 1 < n * n / 8)
        {
            const int u = static_cast<int>(random() % n);
            const int v = static_cast<int>(random() % n);
            edges.push_back({u, v, static_cast<std::int64_t>(random() % 97)});
        }
        const std::array<Pair, 6> pairs{{{6, 7}, {7, 6}, {n - 1, 7}, {8, 9}, {5, 12}, {1, 3}}};
        const Extension sparse(n, edges, fixed);
        const auto answers = sparse.pair_costs(pairs);
        for (std::size_t i = 0; i < pairs.size(); ++i)
        {
            auto terminals = fixed;
            terminals.push_back(pairs[i].first);
            terminals.push_back(pairs[i].second);
            const auto exact = sirkit::minimum_steiner_tree(n, edges, terminals);
            assert(exact && answers[i] == exact->cost);
        }
        edges.push_back({0, 1, kMax});
        const Extension padded(n, edges, fixed);
        assert(padded.costs() == sparse.costs());
        assert(padded.pair_costs(pairs) == answers);
    }

    // 全点間距離に上限ちょうど、上限超過、連結不能の3種類が混在する。
    std::vector<Edge> edges(40, Edge{0, 0, 0});
    for (int i = 1; i <= 4; ++i)
    {
        edges.push_back({i - 1, i, 0});
    }
    edges.push_back({4, 5, kMax});
    edges.push_back({5, 6, 1});
    edges.push_back({4, 7, 0});
    const Extension extension(17, edges, std::array{0, 1, 2, 3, 4});
    assert(extension.cost(5) == kMax && !extension.cost(8));
    expect_error<std::overflow_error>([&] { (void)extension.cost(6); });
    const std::array<Pair, 2> pairs{{{5, 7}, {6, 8}}};
    assert((extension.pair_costs(pairs) == std::vector<Answer>{kMax, {}}));
    expect_error<std::overflow_error>([&] { (void)extension.pair_costs(std::array<Pair, 1>{{{6, 7}}}); });

    // 2^2行では17頂点分に届かない。始点が4個と5個の照会で同じ費用を得る。
    std::vector<Edge> complete;
    for (int v = 1; v < 17; ++v)
    {
        for (int u = 0; u < v; ++u)
        {
            complete.push_back({u, v, static_cast<std::int64_t>(random() % 100)});
        }
    }
    const Extension batch(17, complete, std::array{0, 1});
    const std::array<Pair, 5> groups{{{2, 8}, {3, 9}, {4, 10}, {5, 11}, {6, 12}}};
    const auto all = batch.pair_costs(groups);
    const auto first = batch.pair_costs(std::span(groups).first(4));
    assert(std::equal(first.begin(), first.end(), all.begin()));
    for (std::size_t i = 0; i < groups.size(); ++i)
    {
        const auto [u, v] = groups[i];
        const auto exact = sirkit::minimum_steiner_tree(17, complete, std::array{0, 1, u, v});
        assert(exact && all[i] == exact->cost);
    }
    assert(batch.pair_costs(groups) == all);
}
} // namespace

int main()
{
    check_small_graphs();
    check_limits();
    check_storage();
    check_paths();
    check_density();
}
