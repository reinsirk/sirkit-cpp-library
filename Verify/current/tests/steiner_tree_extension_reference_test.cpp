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
#include <span>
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
    // 左端が共通。要求していない組 (0,3) の上限超過は、ほかの組に影響しない。
    std::vector<Pair> repeated(20, {0, 2});
    std::vector<Answer> expected(20, kMax);
    repeated[2] = {0, 4};
    expected[2].reset();
    repeated[6] = {0, 0};
    expected[6] = 0;
    assert(empty.pair_costs(repeated) == expected);
    repeated.front() = {0, 3};
    expect_error<std::overflow_error>([&] { (void)empty.pair_costs(repeated); });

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
        const std::array<Pair, 2> bad{{{0, 3}, {0, invalid}}};
        expect_error<std::out_of_range>([&] { (void)extension.pair_costs(bad); });
        expect_error<std::out_of_range>([&] { (void)empty.pair_costs(bad); });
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
    // 始点と照会先の経路が重なる場合を、頂点番号を並べ替えた木で確認する。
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

    // 固定端点間の道、追加の2頂点が共有する枝、上限超過、別の成分を同時に含む森。
    const std::vector<Edge> forest{
        {2, 1, 5}, {1, 0, 2}, {1, 3, 7}, {3, 4, 1}, {3, 5, 2}, {1, 6, kMax - 7}, {7, 8, 3}};
    check(9, forest, {2, 0, 2}, enumerate(9, forest));
}

void check_tree_labels()
{
    // 固定端点の成分では自己辺と多重辺を除くと木になる。別の成分には閉路を残す。
    std::mt19937 random(1229364395);
    for (int n : {31, 32, 33, 127, 128, 129, 257})
    {
        std::vector<int> label(n), parent(n), weight(n);
        std::iota(label.begin(), label.end(), 0);
        std::shuffle(label.begin(), label.end(), random);
        std::vector<Edge> edges{{n, n + 1, 2}, {n + 1, n + 2, 3}, {n + 2, n, 4}};
        for (int i = 1; i < n; ++i)
        {
            parent[i] = static_cast<int>(random() % i);
            weight[i] = static_cast<int>(random() % 11);
            edges.push_back({label[i], label[parent[i]], weight[i]});
            edges.push_back({label[parent[i]], label[i], kMax});
            edges.push_back({label[i], label[i], 0});
        }
        std::shuffle(edges.begin(), edges.end(), random);
        const Extension tree(n + 3, edges, std::array{label[0], label[n / 2], label[n - 1]});

        // 根まで親をたどり、どの辺も1回だけ加える。全頂点対を入力順に照合する。
        std::vector<Pair> queries;
        std::vector<Answer> expected;
        std::vector<int> used(n, -1);
        for (int u = 0; u < n; ++u)
        {
            for (int v = 0; v < n; ++v)
            {
                int sum = 0;
                for (int x : {u, v, n / 2, n - 1})
                {
                    while (x != 0 && used[x] != n * u + v)
                    {
                        used[x] = n * u + v;
                        sum += weight[x];
                        x = parent[x];
                    }
                }
                queries.emplace_back(label[u], label[v]);
                expected.emplace_back(sum);
            }
        }
        queries.emplace_back(label[0], n);
        expected.emplace_back(std::nullopt);
        assert(tree.pair_costs(queries) == expected);
        assert(!tree.cost(n + 1));
    }
}

void check_sparse_orders()
{
    // 端点間に高価な辺を足す。最短路は元のパスだが、グラフは木ではない。
    // 折り返す番号順では、再検査が残ってダイクストラ法に移る場合がある。
    for (int n : {63, 64, 65, 95, 96, 97, 129})
    {
        for (bool zigzag : {false, true})
        {
            std::vector<int> path(n - 2);
            for (int i = 0; i < n - 2; ++i)
            {
                path[i] = !zigzag ? i : (i % 2 == 0 ? i / 2 : n - 3 - i / 2);
            }
            std::vector<Edge> edges{{path.front(), path.back(), n}, {path.back(), n - 2, kMax}};
            for (int i = 1; i < n - 2; ++i)
            {
                edges.push_back({path[i - 1], path[i], 1});
            }
            for (int k : {2, 4, 5})
            {
                const Extension graph(n, edges, std::span(path).first(k));
                std::vector<Pair> pairs;
                std::vector<Answer> expected;
                for (int i = 0; i < n - 2; ++i)
                {
                    assert(graph.cost(path[i]) == std::max(k - 1, i));
                    pairs.emplace_back(path[i], path[n / 2]);
                    expected.emplace_back(std::max(n / 2, i));
                }
                pairs.emplace_back(n - 2, n - 1);
                expected.emplace_back(std::nullopt);
                assert(graph.pair_costs(pairs) == expected);
                pairs.resize(3 * n, {path.front(), path.back()});
                expected.resize(3 * n, n - 3);
                pairs.emplace_back(path[1], path[n / 2]);
                expected.emplace_back(n / 2);
                assert(graph.pair_costs(pairs) == expected);
                assert(!graph.cost(n - 1));
                expect_error<std::overflow_error>([&] { (void)graph.cost(n - 2); });
            }
        }
    }
}

void check_pair_groups()
{
    // 直線上の距離を辺の重みにする。固定端点0から遠い方の頂点番号が答え。
    std::vector<Edge> edges;
    for (int v = 1; v < 24; ++v)
    {
        for (int u = 0; u < v; ++u)
        {
            edges.push_back({u, v, v - u});
        }
    }
    const Extension graph(24, edges, std::array{0});
    const auto inspect = [&](const std::vector<Pair> &pairs)
    {
        const auto answers = graph.pair_costs(pairs);
        assert(answers.size() == pairs.size());
        for (std::size_t i = 0; i < pairs.size(); ++i)
        {
            assert(answers[i] == std::max(pairs[i].first, pairs[i].second));
        }
    };

    // 片側だけを見ると始点が多くなるが、左右を合わせるとすべて23にまとめられる。
    std::vector<Pair> requests;
    for (int i = 1; i < 23; ++i)
    {
        requests.emplace_back(i, 23);
    }
    for (int i = 1; i < 23; ++i)
    {
        requests.emplace_back(23, i);
    }
    inspect(requests);

    // そのまま答えられる組が多く、出現回数を優先すると始点が5個から10個に増える。
    requests.assign(30, {0, 0});
    for (int i = 0; i < 5; ++i)
    {
        const int u = i + 1, v = 6 + 2 * i;
        requests.insert(requests.end(), {{u, v}, {u, v + 1}, {v, v}, {v + 1, v + 1}, {0, i + 16}});
    }
    inspect(requests);
    requests.resize(1000, {1, 2});
    inspect(requests);

    // 始点の候補が2個。最後の2行を残すために必要な48要素の前後を調べる。
    requests.clear();
    for (int i = 0; i < 49; ++i)
    {
        requests.emplace_back(i % 2 + 1, i % 21 + 3);
        if (i >= 46)
        {
            inspect(requests);
        }
    }

    // 片端が共通で重複する組が多い。固定端点や両端が等しい組も混ぜ、左右を入れ替えて調べる。
    for (const int root : {0, 7})
    {
        for (const int q : {95, 96, 97})
        {
            requests.clear();
            for (int i = 0; i < q; ++i)
            {
                requests.emplace_back(root, i % 13);
            }
            inspect(requests);
            for (auto &[u, v] : requests)
            {
                std::swap(u, v);
            }
            inspect(requests);
        }
    }
}

void check_density()
{
    // 2辺以上使う経路の費用は最軽辺の重みの2倍以上。直通辺と2辺の経路を比べる。
    for (int direct : {19, 20, 21})
    {
        const std::vector<Edge> edges{
            {0, 1, 10}, {0, 2, 20}, {0, 3, direct}, {1, 2, 20}, {1, 3, 10}, {2, 3, 20}};
        const Extension graph(4, edges, std::array{0, 3});
        assert(graph.cost(0) == std::min(20, direct));
    }
    // 直通辺がなく、2辺分の費用が上限を超える場合にも打ち切れる。
    for (const auto weight : {kMax / 2, kMax / 2 + 1})
    {
        const std::vector<Edge> edges{{0, 1, weight}, {0, 2, weight}, {1, 3, weight}, {2, 3, weight}};
        const Extension graph(4, edges, std::array{0, 3});
        if (weight == kMax / 2)
        {
            assert(graph.cost(0) == kMax - 1);
        }
        else
        {
            expect_error<std::overflow_error>([&] { (void)graph.cost(0); });
        }
    }

    // AVX2では20頂点・固定3点で150辺から全点間距離を使う。96頂点・固定2点では384辺まで並べる。
    for (const auto &[n, k, threshold] :
         std::array<std::array<int, 3>, 4>{{{19, 3, 135}, {20, 3, 150}, {21, 3, 165}, {96, 2, 384}}})
    {
        std::vector<Edge> edges;
        for (int v = 1; v < n; ++v)
        {
            edges.push_back({v - 1, v, 1});
        }
        edges.resize(threshold - 1, {0, n - 1, n});
        const std::array terminals{0, 1, 2};
        for (int delta : {-1, 0, 1})
        {
            assert(static_cast<int>(edges.size()) == threshold + delta);
            const Extension graph(n, edges, std::span(terminals).first(k));
            for (int v = 0; v < n; ++v)
            {
                assert(graph.cost(v) == std::max(v, k - 1));
            }
            edges.push_back({0, n - 1, n});
        }
    }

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

    // 17頂点の完全グラフで、距離表を作らない1始点と、表を共有する複数始点を比べる。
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
    const auto first = batch.pair_costs(std::span(groups).first(1));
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
    check_tree_labels();
    check_sparse_orders();
    check_pair_groups();
    check_density();
}
